#include "CommandLine.h"

using namespace fpe;

const char* CommandLine::usage() {
    return "usage: FpEvalCli --dll <dll> --db <folder> --itype <n> --out <folder> [--preset fvc|all|knbtc]\n"
           "              [--plan <csv>] [--range a-b] [--seed <n>] [--workers <n>] [--timeout-extract <ms>]\n"
           "              [--timeout-compare <ms>] [--score-policy reject|round|accept]\n"
           "              [--templates <dir>] [--no-templates] [--report html,docx]\n"
           "       FpEvalCli --retry <run folder> [--retry-status timeout,crash,host,fail,mismatch] [--workers <n>] ...\n"
           "       FpEvalCli --load <run folder> [--report html,docx]\n";
}

CommandLine CommandLine::parse(const std::vector<std::string>& args) {
    CommandLine cmd;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& option = args[i];
        auto value = [&]() -> std::string {  // 옵션 뒤의 값
            if (i + 1 >= args.size()) throw UsageError("missing value for " + option);
            return args[++i];
        };
        auto number = [&]() -> long long {
            const std::string v = value();
            try {
                return std::stoll(v);
            } catch (const std::exception&) {
                throw UsageError("not a number: " + option + " " + v);
            }
        };
        if (option == "--dll") cmd.config.dll = toPath(value());
        else if (option == "--db") cmd.database = value();
        else if (option == "--itype") cmd.config.iType = static_cast<int>(number());
        else if (option == "--out") cmd.config.outputDir = toPath(value());
        else if (option == "--preset") cmd.preset = value();
        else if (option == "--plan") cmd.planFile = value();
        else if (option == "--range") cmd.range = value();
        else if (option == "--seed") cmd.seed = static_cast<uint64_t>(number()), cmd.seedGiven = true;
        else if (option == "--workers") cmd.config.workers = static_cast<int>(number()), cmd.workersGiven = true;
        else if (option == "--timeout-extract") cmd.config.extractTimeoutMs = static_cast<int>(number()), cmd.extractTimeoutGiven = true;
        else if (option == "--timeout-compare") cmd.config.compareTimeoutMs = static_cast<int>(number()), cmd.compareTimeoutGiven = true;
        else if (option == "--templates") cmd.config.templateDir = toPath(value());
        else if (option == "--no-templates") cmd.config.saveTemplates = false;
        else if (option == "--report") cmd.reportFormats = value();
        else if (option == "--retry") cmd.runFolder = value(), cmd.mode = Mode::Retry;
        else if (option == "--retry-status") cmd.retryStatuses = value();
        else if (option == "--load") cmd.runFolder = value(), cmd.mode = Mode::LoadReport;
        else if (option == "--score-policy") cmd.config.scorePolicy = scorePolicyFromKey(value());
        else throw UsageError("unknown option " + option);
    }
    if (cmd.mode == Mode::NewRun && (cmd.config.dll.empty() || cmd.database.empty() || cmd.config.outputDir.empty()))
        throw UsageError("--dll, --db and --out are required");
    return cmd;
}

std::vector<CallStatus> CommandLine::retryStatusList() const {
    std::vector<CallStatus> list;
    auto has = [&](const char* key) { return retryStatuses.find(key) != std::string::npos; };
    if (has("timeout")) list.push_back(CallStatus::Timeout);
    if (has("crash")) list.push_back(CallStatus::Crash);
    if (has("host")) list.push_back(CallStatus::HostError);
    if (has("fail")) list.push_back(CallStatus::Fail);
    if (has("mismatch")) list.push_back(CallStatus::Mismatch);
    if (has("read")) list.push_back(CallStatus::ReadError);
    return list;
}
