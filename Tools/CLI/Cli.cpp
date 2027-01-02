// SPDX-License-Identifier: Apache-2.0
#include "Tools/CLI/Cli.hpp"

#include "Application/GameManager/GameManager.hpp"
#include "Application/LaunchManager/LaunchManager.hpp"
#include "BuildInfo.hpp"
#include "Core/Configuration/ConfigurationCodec.hpp"
#include "Core/Domain/Identifier.hpp"
#include "Platform/Filesystem/FileGameRepository.hpp"
#include "Platform/Filesystem/Files.hpp"
#include "Platform/Filesystem/SessionLog.hpp"
#include "Platform/Process/TerminationWatcher.hpp"
#include "Tools/CLI/Arguments.hpp"
#include "Tools/Diagnostics/DiagnosticReport.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <ostream>
#include <utility>

namespace protonbsd::cli {
namespace {

using core::Error;
using core::ErrorCode;
using Json = nlohmann::ordered_json;

constexpr const char* help = R"(usage: protonbsd <command> [options]

Games
  list [--json]                        list the registered games
  add <game-id> --exe PATH [--name NAME] [--backend ID] [-- ARGUMENT...]
                                       register a Windows program
  remove <game-id>                     forget a game; its prefix and logs are kept
  configure <game-id> [--backend ID | --no-backend]
            [--env NAME=VALUE]... [--unset-env NAME]...
                                       change the settings of a game, then show them
  run <game-id> [--backend ID] [--env NAME=VALUE]... [-- ARGUMENT...]
                                       run a game and return its exit status
  logs <game-id> [--output] [--path]   show the log of the latest run, or with --output
                                       what the game printed; --path only names the file

System
  diagnose [--json]                    detect the hardware and check the system
  install, update                      not available yet
  version                              show the version of every component
  help                                 show this text
)";

struct Context {
    const Services& services;
    std::ostream& out;
    std::ostream& err;
    platform::FileGameRepository repository;
    application::GameManager games;

    Context(const Services& s, std::ostream& o, std::ostream& e)
        : services(s), out(o), err(e), repository(s.paths.games), games(repository) {}
};

int fail(const Context& context, const Error& error) {
    context.err << "protonbsd: " << error.message << '\n';
    return error.code == ErrorCode::Unavailable ? exitUnavailable : exitFailure;
}

int failUsage(const Context& context, const std::string& message) {
    context.err << "protonbsd: " << message << "\nTry 'protonbsd help'.\n";
    return exitUsage;
}

/// Commands that work on one game take its id as their only operand.
core::Result<std::string> onlyGameId(const Arguments& arguments) {
    if (arguments.positional.size() != 1)
        return Error{ErrorCode::InvalidArgument, "expected exactly one <game-id>"};
    if (!core::isValidIdentifier(arguments.positional.front()))
        return Error{ErrorCode::InvalidArgument,
                     "invalid game id '" + arguments.positional.front() + "'"};
    return arguments.positional.front();
}

core::Result<std::map<std::string, std::string>>
parseAssignments(const std::vector<std::string>& assignments) {
    std::map<std::string, std::string> environment;
    for (const auto& assignment : assignments) {
        const auto equals = assignment.find('=');
        const auto name = assignment.substr(0, equals);
        if (equals == std::string::npos || !core::isValidEnvironmentName(name))
            return Error{ErrorCode::InvalidArgument,
                         "expected NAME=VALUE, got '" + assignment + "'"};
        environment.insert_or_assign(name, assignment.substr(equals + 1));
    }
    return environment;
}

/// Machine settings, then user settings on top.
core::Result<core::Settings> loadDefaults(const platform::Paths& paths) {
    core::Settings defaults;
    for (const auto& path : {paths.systemConfig, paths.userConfig}) {
        const auto content = platform::readFile(path);
        if (!content) {
            if (content.error().code == ErrorCode::NotFound)
                continue;
            return content.error();
        }
        const auto settings = core::parseSettings(content.value(), path.string());
        if (!settings)
            return settings.error();
        defaults = core::mergeSettings(std::move(defaults), settings.value());
    }
    return defaults;
}

int list(Context& context, const Arguments& arguments) {
    if (!arguments.positional.empty())
        return failUsage(context, "list takes no operand");
    const auto listing = context.games.list();
    if (!listing)
        return fail(context, listing.error());

    if (arguments.has("--json")) {
        Json games = Json::array();
        for (const auto& game : listing.value().games)
            games.push_back({{"id", game.id},
                             {"name", game.name},
                             {"executable", game.executable.string()},
                             {"backend", game.settings.backend ? Json(*game.settings.backend)
                                                               : Json(nullptr)}});
        context.out << games.dump(2, ' ', false, Json::error_handler_t::replace) << '\n';
    } else if (listing.value().games.empty() && listing.value().invalid.empty()) {
        context.out << "No game is registered. Add one with 'protonbsd add'.\n";
    } else {
        for (const auto& game : listing.value().games)
            context.out << game.id << "  " << game.name << "  ["
                        << game.settings.backend.value_or("automatic") << "]\n";
    }
    for (const auto& error : listing.value().invalid)
        context.err << "protonbsd: " << error.message << '\n';
    return listing.value().invalid.empty() ? exitSuccess : exitFailure;
}

int add(Context& context, const Arguments& arguments) {
    const auto id = onlyGameId(arguments);
    if (!id)
        return failUsage(context, id.error().message);
    const auto* executable = arguments.value("--exe");
    if (executable == nullptr)
        return failUsage(context, "add needs --exe PATH");

    std::error_code error;
    const auto path = std::filesystem::canonical(*executable, error);
    if (error)
        return fail(context, {ErrorCode::NotFound, *executable + ": " + error.message()});
    if (!std::filesystem::is_regular_file(path, error))
        return fail(context, {ErrorCode::InvalidArgument, path.string() + ": not a file"});

    core::Game game;
    game.id = id.value();
    const auto* name = arguments.value("--name");
    game.name = name != nullptr ? *name : id.value();
    game.executable = path;
    game.arguments = arguments.passthrough;
    if (const auto* backend = arguments.value("--backend"))
        game.settings.backend = *backend;
    if (const auto status = context.games.add(game); !status)
        return fail(context, status.error());
    context.out << "Added " << game.id << ".\n";
    return exitSuccess;
}

int remove(Context& context, const Arguments& arguments) {
    const auto id = onlyGameId(arguments);
    if (!id)
        return failUsage(context, id.error().message);
    if (const auto status = context.games.remove(id.value()); !status)
        return fail(context, status.error());
    context.out << "Removed " << id.value() << ".\n";
    return exitSuccess;
}

int configure(Context& context, const Arguments& arguments) {
    const auto id = onlyGameId(arguments);
    if (!id)
        return failUsage(context, id.error().message);

    application::SettingsChange change;
    if (const auto* backend = arguments.value("--backend"))
        change.backend = *backend;
    change.clearBackend = arguments.has("--no-backend");
    if (change.backend && change.clearBackend)
        return failUsage(context, "--backend and --no-backend exclude each other");
    auto environment = parseAssignments(arguments.all("--env"));
    if (!environment)
        return failUsage(context, environment.error().message);
    change.setEnvironment = std::move(environment).value();
    for (const auto& name : arguments.all("--unset-env"))
        change.unsetEnvironment.insert(name);

    const auto game = context.games.configure(id.value(), change);
    if (!game)
        return fail(context, game.error());
    context.out << core::serializeGame(game.value());
    return exitSuccess;
}

int runGame(Context& context, const Arguments& arguments) {
    const auto id = onlyGameId(arguments);
    if (!id)
        return failUsage(context, id.error().message);
    auto environment = parseAssignments(arguments.all("--env"));
    if (!environment)
        return failUsage(context, environment.error().message);
    // Checked first so that a mistyped id does not leave a log behind.
    if (const auto game = context.games.find(id.value()); !game)
        return fail(context, game.error());
    auto defaults = loadDefaults(context.services.paths);
    if (!defaults)
        return fail(context, defaults.error());

    application::LaunchRequest request{id.value(), arguments.passthrough, {}};
    request.overrides.environment = std::move(environment).value();
    if (const auto* backend = arguments.value("--backend"))
        request.overrides.backend = *backend;

    core::EventBus events;
    const auto log = platform::SessionLog::open(context.services.paths.logs, id.value(), events);
    if (!log) // a full disk is no reason to refuse to run the game
        context.err << "protonbsd: no log for this run: " << log.error().message << '\n';

    else
        request.output = log.value()->outputPath();

    application::LaunchManager launcher(context.games, context.services.runtimes, events,
                                        std::move(defaults).value(),
                                        context.services.paths.prefixes);
    const platform::TerminationWatcher watcher([&] { launcher.terminate(); });
    const auto outcome = launcher.launch(request);
    if (outcome)
        return outcome.value().exitStatus;
    if (outcome.error().code == ErrorCode::Cancelled) {
        context.err << "protonbsd: stopped\n";
        return exitStopped;
    }
    return fail(context, outcome.error());
}

int logs(Context& context, const Arguments& arguments) {
    const auto id = onlyGameId(arguments);
    if (!id)
        return failUsage(context, id.error().message);
    const auto latest = platform::latestLog(context.services.paths.logs, id.value());
    if (!latest)
        return fail(context, latest.error());
    const auto path =
        arguments.has("--output") ? platform::SessionLog::outputOf(latest.value()) : latest.value();
    if (arguments.has("--path")) {
        context.out << path.string() << '\n';
        return exitSuccess;
    }
    std::ifstream log(path); // absent when the game never started
    for (std::string line; std::getline(log, line);)
        context.out << line << '\n';
    return exitSuccess;
}

int diagnose(Context& context, const Arguments& arguments) {
    if (!arguments.positional.empty())
        return failUsage(context, "diagnose takes no operand");
    auto hardware = context.services.hardware.probe();
    if (!hardware)
        return fail(context, hardware.error());
    for (const auto& error : context.services.moduleErrors)
        hardware.value().warnings.push_back("module manifest: " + error.message);

    const auto report =
        diagnostics::buildReport(std::move(hardware).value(), context.services.runtimes.modules(),
                                 context.services.runtimes.examine());
    context.out << (arguments.has("--json") ? diagnostics::renderJson(report)
                                            : diagnostics::renderText(report));
    return report.hasFailure() ? exitFailure : exitSuccess;
}

int version(Context& context, const Arguments&) {
    context.out << "protonbsd " << build::version << '\n';
    for (const auto& component : build::components)
        context.out << "  " << component.id << ' ' << component.version << '\n';
    return exitSuccess;
}

int showHelp(Context& context, const Arguments&) {
    context.out << help;
    return exitSuccess;
}

int notAvailableYet(Context& context, const Arguments&) {
    return fail(context, {ErrorCode::Unavailable,
                          "this command needs the component manager, which does not exist yet"});
}

struct Command {
    OptionSpec options;
    bool acceptsPassthrough;
    int (*execute)(Context&, const Arguments&);
};

const std::map<std::string, Command>& commands() {
    static const std::map<std::string, Command> table{
        {"add", {{{}, {"--exe", "--name", "--backend"}}, true, add}},
        {"configure",
         {{{"--no-backend"}, {"--backend", "--env", "--unset-env"}}, false, configure}},
        {"diagnose", {{{"--json"}, {}}, false, diagnose}},
        {"help", {{}, false, showHelp}},
        {"install", {{}, false, notAvailableYet}},
        {"list", {{{"--json"}, {}}, false, list}},
        {"logs", {{{"--output", "--path"}, {}}, false, logs}},
        {"remove", {{}, false, remove}},
        {"run", {{{}, {"--backend", "--env"}}, true, runGame}},
        {"update", {{}, false, notAvailableYet}},
        {"version", {{}, false, version}},
    };
    return table;
}

} // namespace

int run(const std::vector<std::string>& arguments, const Services& services, std::ostream& out,
        std::ostream& err) {
    Context context(services, out, err);
    if (arguments.empty()) {
        err << help;
        return exitUsage;
    }
    auto name = arguments.front();
    if (name == "--help" || name == "-h")
        name = "help";
    else if (name == "--version")
        name = "version";

    const auto command = commands().find(name);
    if (command == commands().end())
        return failUsage(context, "unknown command '" + name + "'");
    const auto parsed =
        parseArguments({arguments.begin() + 1, arguments.end()}, command->second.options);
    if (!parsed)
        return failUsage(context, parsed.error().message);
    if (!parsed.value().passthrough.empty() && !command->second.acceptsPassthrough)
        return failUsage(context, name + " takes no argument after --");
    return command->second.execute(context, parsed.value());
}

} // namespace protonbsd::cli
