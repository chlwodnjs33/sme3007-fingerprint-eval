#include "eval/RunFolder.h"

#include <algorithm>
#include <cstdlib>

#include "eval/Csv.h"
#include "eval/Errors.h"
#include "eval/Image.h"
#include "eval/IniFile.h"
#include "eval/PlanFile.h"

namespace fpe {

fs::path RunFolder::uniquePath(const fs::path& base) {
    std::error_code ec;
    fs::path dir = base / ("run_" + nowCompact());
    for (int k = 2; fs::exists(dir, ec); ++k) dir = base / ("run_" + nowCompact() + "_" + std::to_string(k));
    return dir;
}

void RunFolder::writeInfo(const RunResult& r, const Database& db, const Plan& plan, const char* state) {
    const RunConfig& c = r.config;
    IniFile ini;
    ini["state"] = state;
    ini["dll"] = toUtf8(c.dll);
    ini["dll_sha256"] = r.dllSha256;
    ini["dll_bits"] = std::to_string(r.dllBits);
    ini["host_info"] = r.hostInfo;
    ini["itype"] = std::to_string(c.iType);
    ini["image_size"] = std::to_string(c.imageWidth) + "x" + std::to_string(c.imageHeight);
    ini["database"] = toUtf8(db.root());
    ini["naming"] = std::to_string(static_cast<int>(db.scheme()));
    ini["plan_rules"] = plan.rulesText;
    ini["plan_seed"] = std::to_string(plan.seed);
    ini["workers"] = std::to_string(c.workers);
    ini["extract_timeout_ms"] = std::to_string(c.extractTimeoutMs);
    ini["compare_timeout_ms"] = std::to_string(c.compareTimeoutMs);
    ini["score_policy"] = toKey(c.scorePolicy);
    ini["eer_method"] = c.metricOptions.eerMethod == MetricOptions::EerMethod::FvcEstimate ? "fvc" : "interpolated";
    ini["probe_failure"] = c.metricOptions.probeFailure == MetricOptions::ProbeFailure::AsEnrollFailure ? "EF" : "MF";
    ini["output_dir"] = toUtf8(c.outputDir);
    ini["template_dir"] = toUtf8(r.templateDir);
    ini["save_templates"] = c.saveTemplates ? "1" : "0";
    ini["parent_run"] = r.parentRun;
    ini["started_at"] = r.startedAt;
    ini["finished_at"] = r.finishedAt;
    ini["elapsed_sec"] = formatDouble(r.elapsedSec, 3);
    ini["cancelled"] = r.cancelled ? "1" : "0";
    ini["worker_restarts"] = std::to_string(r.workerRestarts);
    ini.save(r.runDir / "run.ini", "fpeval run description");
}

LoadedRun RunFolder::load(const fs::path& runDir, const fs::path& dbOverride) {
    IniFile ini;
    try {
        ini = IniFile::load(runDir / "run.ini");
    } catch (const FileError&) {
        throw EvalError("not an evaluation folder (run.ini missing): " + toUtf8(runDir));
    }
    auto toInt = [&](const char* key) { return std::atoi(ini[key].c_str()); };

    LoadedRun loaded;
    loaded.db = std::make_shared<Database>();
    loaded.result = std::make_shared<RunResult>();
    RunResult& r = *loaded.result;
    RunConfig& c = r.config;
    c.dll = toPath(ini["dll"]);
    c.iType = toInt("itype");
    if (const SensorProfile* sensor = SensorProfile::find(c.iType)) c.imageWidth = sensor->width, c.imageHeight = sensor->height;
    c.workers = std::max(1, toInt("workers"));
    c.extractTimeoutMs = toInt("extract_timeout_ms");
    c.compareTimeoutMs = toInt("compare_timeout_ms");
    c.scorePolicy = scorePolicyFromKey(ini["score_policy"]);
    c.metricOptions.eerMethod = ini["eer_method"] == "interpolated" ? MetricOptions::EerMethod::Interpolated : MetricOptions::EerMethod::FvcEstimate;
    c.metricOptions.probeFailure = ini["probe_failure"] == "MF" ? MetricOptions::ProbeFailure::AsMatchFailure : MetricOptions::ProbeFailure::AsEnrollFailure;
    c.outputDir = runDir.parent_path();
    c.saveTemplates = ini["save_templates"] != "0";
    r.runDir = runDir;
    r.templateDir = toPath(ini["template_dir"]);
    r.dllSha256 = ini["dll_sha256"];
    r.dllBits = toInt("dll_bits");
    r.hostInfo = ini["host_info"];
    r.parentRun = ini["parent_run"];
    r.startedAt = ini["started_at"];
    r.finishedAt = ini["finished_at"];
    r.elapsedSec = std::atof(ini["elapsed_sec"].c_str());
    r.cancelled = ini["state"] != "finished";
    r.completed = !r.cancelled;
    r.workerRestarts = toInt("worker_restarts");

    // DB와 계획 복원
    const fs::path dbRoot = dbOverride.empty() ? toPath(ini["database"]) : dbOverride;
    try {
        loaded.db->scan(dbRoot, static_cast<NamingScheme>(toInt("naming")));
    } catch (const DatabaseError& e) {
        throw DatabaseError("database of this run: " + std::string(e.what()) + " (select the database folder if it moved)");
    }
    try {
        loaded.plan = std::make_shared<Plan>(PlanFile::load(*loaded.db, runDir / "plan.csv"));
    } catch (const EvalError& e) {
        throw PlanError("plan.csv: " + std::string(e.what()));
    }
    if (!ini["plan_rules"].empty()) loaded.plan->rulesText = ini["plan_rules"];
    loaded.plan->source = "loaded run " + toUtf8(runDir.filename());

    const size_t sampleCount = loaded.db->samples().size();
    r.enrolls.assign(sampleCount, {});
    r.attempts.assign(sampleCount, {});
    r.compares.assign(loaded.plan->comparisons.size(), {});
    loadLogs(runDir, *loaded.db, r);
    return loaded;
}

void RunFolder::loadLogs(const fs::path& runDir, const Database& db, RunResult& r) {
    // CsvRow의 operator[] 로 열 이름을 써서 값을 꺼낸다
    auto fillCommon = [](const CsvRow& row, CallRecord& rec) {
        rec.status = callStatusFromString(row["status"]);
        rec.ret = static_cast<int>(row.number("return"));
        rec.errorCode = static_cast<int>(row.number("error_code"));
        rec.message = row["error_message"];
        rec.detail = row["detail"];
        rec.algoMs = row.number("algo_ms");
        rec.wallMs = row.number("wall_ms");
        rec.flags = static_cast<uint32_t>(row.number("flags"));
        rec.worker = static_cast<int>(row.number("worker"));
        rec.reused = row["source"] == "reused";
        rec.done = true;
    };

    std::vector<CsvRow> extractRows, compareRows;
    try {
        extractRows = readCsvTable(runDir / "logs" / "extract.csv");
    } catch (const FileError&) {
        throw EvalError("logs/extract.csv missing");
    }
    for (const CsvRow& row : extractRows) {
        const int s = db.findSample(row["sample"]);
        if (s < 0) continue;
        ExtractRecord rec;
        fillCommon(row, rec);
        rec.sample = s;
        rec.enroll = row["function"] == "KISA_Enroll";
        rec.size = static_cast<int>(row.number("size"));
        (rec.enroll ? r.enrolls : r.attempts)[s] = rec;
    }

    try {
        compareRows = readCsvTable(runDir / "logs" / "compare.csv");
    } catch (const FileError&) {
        throw EvalError("logs/compare.csv missing");
    }
    for (const CsvRow& row : compareRows) {
        const size_t i = static_cast<size_t>(row.number("order"));
        if (i >= r.compares.size()) continue;
        CompareRecord rec;
        fillCommon(row, rec);
        rec.planIndex = static_cast<int>(i);
        rec.score = row.number("score");
        rec.rawScore = row.number("raw_score");
        // 'outcome' 열이 없는 옛 로그는 상태와 설명으로 분류를 추정한다
        const std::string outcome = row["outcome"];
        if (!outcome.empty()) rec.outcome = attemptOutcomeFromCode(outcome);
        else if (rec.ok()) rec.outcome = AttemptOutcome::Ok;
        else if (rec.detail.rfind("no enrollment", 0) == 0) rec.outcome = AttemptOutcome::EnrollFailure;
        else if (rec.detail.rfind("no attempt", 0) == 0) rec.outcome = AttemptOutcome::ProbeFailure;
        else rec.outcome = AttemptOutcome::MatchFailure;
        r.compares[i] = rec;
    }
}

}  // namespace fpe
