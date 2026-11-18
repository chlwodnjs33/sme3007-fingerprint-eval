#include "AppState.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <thread>

AppState::AppState(QObject* parent) : QObject(parent) {
    workers = static_cast<int>(std::max(1u, std::min(16u, std::thread::hardware_concurrency())));
    rules = fpe::presetRules(fpe::PlanPreset::FvcProtocol);
}

fpe::RunConfig AppState::makeRunConfig() const {
    fpe::RunConfig c;
    c.dll = qpath(dllPath);
    c.iType = iType;
    if (const fpe::SensorProfile* sp = fpe::findSensor(iType)) c.imageWidth = sp->width, c.imageHeight = sp->height;
    c.workers = workers;
    c.extractTimeoutMs = extractTimeoutMs;
    c.compareTimeoutMs = compareTimeoutMs;
    c.scorePolicy = scorePolicy;
    c.metricOptions = metricOptions;
    c.outputDir = qpath(outputDir);
    c.templateDir = qpath(templateDir);
    c.saveTemplates = saveTemplates;
    return c;
}

bool AppState::readyToRun(QString* why) const {
    auto no = [&](const QString& m) {
        if (why) *why = m;
        return false;
    };
    if (!dllOk) return no(tr("평가할 알고리즘 DLL을 선택하세요."));
    if (!db) return no(tr("테스트 DB 폴더를 선택하세요."));
    if (!plan || plan->comparisons.empty()) return no(tr("시험 계획에 비교 쌍이 없습니다."));
    if (outputDir.isEmpty()) return no(tr("평가 결과 저장 폴더를 선택하세요."));
    return true;
}

void AppState::setDll(const QString& path) {
    dllPath = path;
    dllOk = false;
    dllBits = 0;
    if (path.isEmpty()) {
        dllInfo.clear();
    } else {
        std::string err;
        dllBits = fpe::dllPointerBits(qpath(path), &err);
        if (!dllBits) {
            dllInfo = tr("사용할 수 없는 파일: %1").arg(qs(err));
        } else {
            QStringList missing;
            const auto ex = fpe::dllExports(qpath(path));
            for (const char* f : {"KISA_Enroll", "KISA_Attempt", "KISA_Compare"}) {
                bool found = false;
                for (const auto& e : ex)
                    if (e == f || e.rfind(std::string("_") + f + "@", 0) == 0 || e.rfind(std::string(f) + "@", 0) == 0) found = true;
                if (!found) missing << f;
            }
            std::string hostErr;
            const bool host = !fpe::findHostExecutable(dllBits, &hostErr).empty();
            if (!missing.isEmpty()) dllInfo = tr("%1-bit DLL, 필수 함수 없음: %2").arg(dllBits).arg(missing.join(", "));
            else if (!host) dllInfo = tr("%1-bit DLL, 실행 호스트 없음: %2").arg(dllBits).arg(qs(hostErr));
            else {
                dllOk = true;
                dllInfo = tr("%1-bit DLL · KISA_Enroll / KISA_Attempt / KISA_Compare 확인 · SHA-256 %2…")
                              .arg(dllBits)
                              .arg(qs(fpe::sha256File(qpath(path))).left(16));
            }
        }
    }
    emit setupChanged();
}

void AppState::setDatabase(const QString& path, fpe::NamingScheme s) {
    dbPath = path;
    scheme = s;
    db.reset();
    duplicateImages = 0;
    if (!path.isEmpty()) {
        auto d = std::make_shared<fpe::Database>();
        std::string err;
        if (d->scan(qpath(path), s, &err)) {
            db = d;
            duplicateImages = d->computeContentHashes();  // identical images under different names are never paired
            dbInfo = qs(d->summary()) + tr(" · 파일명 규칙: ") + qs(d->schemeName());
            if (duplicateImages) dbInfo += tr(" · 내용이 같은 영상 %1장 (서로 비교하지 않음)").arg(duplicateImages);
            // guess the sensor (iType) from the first image
            const auto& first = d->samples().front();
            fpe::GrayImage img;
            std::string e;
            const std::string ext = fpe::toLower(fpe::toUtf8(first.path.extension()));
            if (ext == ".raw") {
                std::error_code ec;
                const auto size = fpe::fs::file_size(first.path, ec);
                for (const auto& sp : fpe::sensorProfiles())
                    if (!ec && size == static_cast<uintmax_t>(sp.width) * sp.height) iType = sp.iType;
            } else if (fpe::loadImage(first.path, img, &e)) {
                for (const auto& sp : fpe::sensorProfiles())
                    if (sp.width == img.width && sp.height == img.height) iType = sp.iType;
            }
        } else {
            dbInfo = qs(err);
        }
    } else {
        dbInfo.clear();
    }
    emit setupChanged();
    regeneratePlan();
}

void AppState::setIType(int t) {
    iType = t;
    emit setupChanged();
}

namespace {
std::shared_ptr<fpe::Plan> applyPartial(const std::shared_ptr<fpe::Plan>& base, const fpe::Database* db, bool on, size_t first,
                                        size_t last) {
    if (!base || !db || !on) return base;
    return std::make_shared<fpe::Plan>(fpe::slicePlan(*base, db->samples().size(), first, last ? last : base->comparisons.size()));
}
}  // namespace

void AppState::regeneratePlan() {
    planFile.clear();
    if (db) basePlan = std::make_shared<fpe::Plan>(fpe::generatePlan(*db, rules));
    else basePlan.reset();
    plan = applyPartial(basePlan, db.get(), partial, partialFirst, partialLast);
    emit planChanged();
}

void AppState::setPartial(bool on, size_t first, size_t last) {
    partial = on;
    partialFirst = first;
    partialLast = last;
    plan = applyPartial(basePlan, db.get(), partial, partialFirst, partialLast);
    emit planChanged();
}

bool AppState::loadRunFolder(const QString& dir, QString* error) {
    auto d = std::make_shared<fpe::Database>();
    auto p = std::make_shared<fpe::Plan>();
    auto r = std::make_shared<fpe::RunResult>();
    std::string err;
    if (!fpe::loadRun(qpath(dir), *d, *p, *r, &err)) {
        if (error) *error = qs(err);
        return false;
    }
    metricOptions = r->config.metricOptions;
    setResult(r, d, p);
    return true;
}

bool AppState::loadPlanFile(const QString& file, QString* error) {
    if (!db) {
        if (error) *error = tr("먼저 테스트 DB를 선택하세요.");
        return false;
    }
    auto p = std::make_shared<fpe::Plan>();
    std::string err;
    if (!fpe::loadPlan(*db, qpath(file), *p, &err)) {
        if (error) *error = qs(err);
        return false;
    }
    basePlan = p;
    planFile = file;
    plan = applyPartial(basePlan, db.get(), partial, partialFirst, partialLast);
    emit planChanged();
    return true;
}

void AppState::setResult(std::shared_ptr<fpe::RunResult> r, std::shared_ptr<const fpe::Database> d,
                         std::shared_ptr<const fpe::Plan> p) {
    result = std::move(r);
    resultDb = std::move(d);
    resultPlan = std::move(p);
    if (result && resultPlan) metrics = result->metrics(*resultPlan);
    emit resultChanged();
    emit metricsChanged();
}

void AppState::setMetricOptions(const fpe::MetricOptions& o) {
    metricOptions = o;
    if (result && resultPlan) {
        result->config.metricOptions = o;
        metrics = result->metrics(*resultPlan);
        emit metricsChanged();
    }
}

void AppState::setRunning(bool r) {
    running = r;
    emit runningChanged(r);
}

void AppState::loadSettings() {
    QSettings s;
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/FpEval";
    outputDir = s.value("outputDir", docs + "/results").toString();
    templateDir = s.value("templateDir", docs + "/templates").toString();
    reportDir = s.value("reportDir").toString();
    workers = s.value("workers", workers).toInt();
    extractTimeoutMs = s.value("extractTimeoutMs", extractTimeoutMs).toInt();
    compareTimeoutMs = s.value("compareTimeoutMs", compareTimeoutMs).toInt();
    scorePolicy = static_cast<fpe::ScorePolicy>(s.value("scorePolicy", static_cast<int>(scorePolicy)).toInt());
    const QString dll = s.value("dllPath").toString();
    const QString dbp = s.value("dbPath").toString();
    if (!dll.isEmpty() && QFile::exists(dll)) setDll(dll);
    if (!dbp.isEmpty() && QDir(dbp).exists()) setDatabase(dbp, static_cast<fpe::NamingScheme>(s.value("scheme", 0).toInt()));
    if (s.contains("iType")) setIType(s.value("iType").toInt());
}

void AppState::saveSettings() const {
    QSettings s;
    s.setValue("outputDir", outputDir);
    s.setValue("templateDir", templateDir);
    s.setValue("reportDir", reportDir);
    s.setValue("workers", workers);
    s.setValue("extractTimeoutMs", extractTimeoutMs);
    s.setValue("compareTimeoutMs", compareTimeoutMs);
    s.setValue("scorePolicy", static_cast<int>(scorePolicy));
    s.setValue("dllPath", dllPath);
    s.setValue("dbPath", dbPath);
    s.setValue("scheme", static_cast<int>(scheme));
    s.setValue("iType", iType);
}
