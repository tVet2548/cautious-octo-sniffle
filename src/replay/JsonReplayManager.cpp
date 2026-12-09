#include "JsonReplayManager.hpp"

#include "ILLDiagnosticLog.hpp"
#include "ILLPlatformBudget.hpp"

#include <Geode/Geode.hpp>
#include <asp/fs/File.hpp>
#include <asp/fs/Path.hpp>
#include <asp/fs/fs.hpp>
#include <matjson.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
#include <span>

using namespace geode::prelude;

namespace illsolver::replay {
    namespace {
        constexpr std::string_view kSchema = "ill-auto-solver/replay-v1";

        template <class T>
        Result<T> required(matjson::Value const& value, std::string_view key) {
            auto field = value.get(key);
            if (field.isErr()) {
                return Err(fmt::format("Missing '{}': {}", key, field.unwrapErr()));
            }
            auto converted = field.unwrap().as<T>();
            if (converted.isErr()) {
                return Err(fmt::format("Invalid '{}': {}", key, converted.unwrapErr()));
            }
            return Ok(converted.unwrap());
        }

        bool validButton(std::uint64_t value) noexcept {
            return value >= 1 && value <= 3;
        }

        bool validPlayer(std::uint64_t value) noexcept {
            return value == 1 || value == 2;
        }

        Result<asp::fs::Path> replayDirectory() {
            auto* mod = Mod::get();
            if (!mod) return Err("Geode mod context is unavailable");
            auto directory = mod->getSaveDir() / "replays";
            auto created = asp::fs::createDirAll(directory);
            if (created.isErr()) return Err(fmt::format("Cannot create replay directory: {}", created.unwrapErr()));
            return Ok(std::move(directory));
        }
    }

    Result<std::string> JsonReplayManager::normalizeName(std::string_view input) {
        if (input.empty() || input.size() > 48) return Err("Replay name must contain 1-48 characters");
        if (input.size() >= 5 && input.substr(input.size() - 5) == ".json") {
            input.remove_suffix(5);
        }
        if (input.empty() || input.size() > 48) return Err("Replay name must contain 1-48 characters");

        std::string name;
        name.reserve(input.size() + 5);
        for (unsigned char ch : input) {
            if (std::isalnum(ch) || ch == '-' || ch == '_') {
                name.push_back(static_cast<char>(ch));
            } else {
                return Err("Replay name may contain only letters, digits, '-' and '_'");
            }
        }
        if (name.empty()) return Err("Replay name is empty");
        name += ".json";
        return Ok(std::move(name));
    }

    Result<ReplayData> JsonReplayManager::parse(std::string_view source) {
        if (source.empty()) return Err("Replay JSON is empty");
        if (source.size() > platform::kReplayFileCapBytes) return Err("Replay JSON exceeds this platform's file-size cap");

        auto parsed = matjson::Value::parse(source);
        if (parsed.isErr()) {
            const auto error = parsed.unwrapErr();
            ILL_LOG_WARN("Replay JSON parse failed at line {} column {}: {}", error.line, error.column, error.message);
            return Err(fmt::format("JSON parse error at {}:{}: {}", error.line, error.column, error.message));
        }

        auto root = parsed.unwrap();
        if (!root.contains("schema") || !root.contains("metadata") || !root.contains("inputs")) {
            return Err("Replay is missing schema, metadata, or inputs");
        }
        auto schemaField = root.get("schema");
        if (schemaField.isErr()) return Err("Replay schema field is missing");
        auto schemaResult = schemaField.unwrap().as<std::string>();
        if (schemaResult.isErr() || schemaResult.unwrap() != kSchema) return Err("Unsupported replay schema");

        auto metadataResult = root.get("metadata");
        if (metadataResult.isErr()) return Err("Replay metadata is missing");
        const auto& metadata = metadataResult.unwrap();

        ReplayData replay;
        GEODE_UNWRAP_INTO(replay.metadata.levelId, required<std::int64_t>(metadata, "levelId"));
        GEODE_UNWRAP_INTO(replay.metadata.levelName, required<std::string>(metadata, "levelName"));
        GEODE_UNWRAP_INTO(replay.metadata.gdVersion, required<std::string>(metadata, "gdVersion"));
        std::uint64_t physicsHz = 0;
        std::uint64_t attempts = 0;
        GEODE_UNWRAP_INTO(physicsHz, required<std::uint64_t>(metadata, "physicsHz"));
        GEODE_UNWRAP_INTO(replay.metadata.dual, required<bool>(metadata, "dual"));
        GEODE_UNWRAP_INTO(attempts, required<std::uint64_t>(metadata, "attempts"));

        if (physicsHz > std::numeric_limits<std::uint16_t>::max()) return Err("Replay physicsHz is out of range");
        if (attempts > std::numeric_limits<std::uint32_t>::max()) return Err("Replay attempts is out of range");
        replay.metadata.physicsHz = static_cast<std::uint16_t>(physicsHz);
        replay.metadata.attempts = static_cast<std::uint32_t>(attempts);

        if (replay.metadata.levelId < 0) return Err("Level ID cannot be negative");
        if (replay.metadata.levelName.size() > 256) return Err("Level name is too long");
        if (replay.metadata.gdVersion != "2.2091") return Err("Replay targets a different Geometry Dash version");
        if (replay.metadata.physicsHz != 240) return Err("Replay physicsHz must be 240");

        if (metadata.contains("createdUtc")) {
            auto value = metadata["createdUtc"].as<std::string>();
            if (value.isErr()) return Err("Replay createdUtc must be a string");
            replay.metadata.createdUtc = value.unwrap();
            if (replay.metadata.createdUtc.size() != 20
                || replay.metadata.createdUtc[4] != '-'
                || replay.metadata.createdUtc[7] != '-'
                || replay.metadata.createdUtc[10] != 'T'
                || replay.metadata.createdUtc[13] != ':'
                || replay.metadata.createdUtc[16] != ':'
                || replay.metadata.createdUtc[19] != 'Z') {
                return Err("Replay createdUtc must use YYYY-MM-DDTHH:MM:SSZ");
            }
            for (std::size_t i = 0; i < replay.metadata.createdUtc.size(); ++i) {
                if (i == 4 || i == 7 || i == 10 || i == 13 || i == 16 || i == 19) continue;
                if (!std::isdigit(static_cast<unsigned char>(replay.metadata.createdUtc[i]))) {
                    return Err("Replay createdUtc contains an invalid character");
                }
            }
        }
        if (metadata.contains("solver")) {
            auto value = metadata["solver"].as<std::string>();
            if (value.isErr()) return Err("Replay solver must be a string");
            replay.metadata.solver = value.unwrap();
            if (replay.metadata.solver.size() > 64) return Err("Replay solver label is too long");
        }

        auto inputsValue = root.get("inputs");
        if (inputsValue.isErr()) return Err("Replay inputs are missing");
        auto arrayResult = inputsValue.unwrap().asArray();
        if (arrayResult.isErr()) return Err("Replay inputs must be an array");
        const auto& array = arrayResult.unwrap();
        if (array.size() > platform::kReplayInputCap) return Err("Replay has more inputs than this platform allows");

        replay.inputs.reserve(array.size());
        std::uint64_t previousStep = 0;
        bool first = true;
        for (auto const& item : array) {
            InputEvent event;
            std::uint64_t button = 0;
            std::uint64_t player = 0;
            GEODE_UNWRAP_INTO(event.step, required<std::uint64_t>(item, "step"));
            GEODE_UNWRAP_INTO(button, required<std::uint64_t>(item, "button"));
            GEODE_UNWRAP_INTO(event.pressed, required<bool>(item, "pressed"));
            GEODE_UNWRAP_INTO(player, required<std::uint64_t>(item, "player"));
            if (!validButton(button)) return Err("Replay contains an unknown button code");
            if (!validPlayer(player)) return Err("Replay player index must be 1 or 2");
            if (!first && event.step < previousStep) return Err("Replay inputs must be sorted by physics step");
            first = false;
            previousStep = event.step;
            event.button = static_cast<ReplayButton>(button);
            event.player = static_cast<std::uint8_t>(player);
            replay.inputs.push_back(event);
        }
        if (!replay.metadata.dual) {
            for (auto const& event : replay.inputs) {
                if (event.player == 2) return Err("Non-dual replay contains player 2 input");
            }
        }
        ILL_LOG_INFO("Replay JSON validated: level={}, inputs={}, dual={}", replay.metadata.levelId, replay.inputs.size(), replay.metadata.dual);
        return Ok(std::move(replay));
    }

    Result<std::string> JsonReplayManager::serialize(ReplayData const& replay) {
        if (replay.inputs.size() > platform::kReplayInputCap) return Err("Replay exceeds this platform's input cap");
        if (replay.metadata.levelId < 0) return Err("Level ID cannot be negative");
        if (replay.metadata.gdVersion != "2.2091" || replay.metadata.physicsHz != 240) {
            return Err("Replay metadata does not match GD 2.2091 / 240 Hz");
        }
        if (replay.metadata.levelName.size() > 256 || replay.metadata.solver.size() > 64) {
            return Err("Replay metadata string exceeds its schema limit");
        }
        if (!replay.metadata.createdUtc.empty()) {
            const auto& stamp = replay.metadata.createdUtc;
            if (stamp.size() != 20 || stamp[4] != '-' || stamp[7] != '-' || stamp[10] != 'T'
                || stamp[13] != ':' || stamp[16] != ':' || stamp[19] != 'Z') {
                return Err("Replay createdUtc must use YYYY-MM-DDTHH:MM:SSZ");
            }
            for (std::size_t i = 0; i < stamp.size(); ++i) {
                if (i == 4 || i == 7 || i == 10 || i == 13 || i == 16 || i == 19) continue;
                if (!std::isdigit(static_cast<unsigned char>(stamp[i]))) {
                    return Err("Replay createdUtc contains an invalid character");
                }
            }
        }

        matjson::Value root = matjson::Value::object();
        root.set("schema", std::string(kSchema));

        matjson::Value metadata = matjson::Value::object();
        metadata.set("levelId", replay.metadata.levelId);
        metadata.set("levelName", replay.metadata.levelName);
        metadata.set("gdVersion", replay.metadata.gdVersion);
        metadata.set("physicsHz", replay.metadata.physicsHz);
        metadata.set("dual", replay.metadata.dual);
        metadata.set("attempts", replay.metadata.attempts);
        if (!replay.metadata.createdUtc.empty()) metadata.set("createdUtc", replay.metadata.createdUtc);
        metadata.set("solver", replay.metadata.solver);
        root.set("metadata", std::move(metadata));

        matjson::Value inputs = matjson::Value::array();
        std::uint64_t previousStep = 0;
        bool first = true;
        for (auto const& event : replay.inputs) {
            const auto button = static_cast<std::uint64_t>(event.button);
            if (!validButton(button) || !validPlayer(event.player)) return Err("Replay contains an invalid input event");
            if (!replay.metadata.dual && event.player == 2) return Err("Non-dual replay cannot contain player 2 input");
            if (!first && event.step < previousStep) return Err("Replay inputs must be sorted by physics step");
            first = false;
            previousStep = event.step;
            inputs.push(matjson::makeObject({
                {"step", matjson::Value(event.step)},
                {"button", matjson::Value(button)},
                {"pressed", matjson::Value(event.pressed)},
                {"player", matjson::Value(event.player)},
            }));
        }
        root.set("inputs", std::move(inputs));

        auto output = root.dump(2);
        if (output.size() > platform::kReplayFileCapBytes) return Err("Serialized replay exceeds this platform's file-size cap");
        return Ok(std::move(output));
    }

    Result<std::string> JsonReplayManager::readFile(std::string_view name) {
        GEODE_UNWRAP_INTO(auto normalized, normalizeName(name));
        GEODE_UNWRAP_INTO(auto directory, replayDirectory());
        const auto path = directory / normalized;
        GEODE_UNWRAP_INTO(auto file, asp::fs::File::open(path));

        std::string data;
        data.reserve(std::min<std::size_t>(platform::kReplayFileCapBytes, 64u * 1024u));
        std::array<std::uint8_t, 4096> buffer{};
        for (;;) {
            GEODE_UNWRAP_INTO(auto bytesRead, file.read(buffer));
            if (bytesRead == 0) break;
            if (data.size() + bytesRead > platform::kReplayFileCapBytes) {
                return Err("Replay file exceeds the configured platform limit");
            }
            data.append(reinterpret_cast<char const*>(buffer.data()), bytesRead);
        }
        ILL_LOG_DEBUG("Read replay file '{}' ({} bytes)", normalized, data.size());
        return Ok(std::move(data));
    }

    Result<> JsonReplayManager::writeFile(std::string_view name, std::string_view json) {
        if (json.empty() || json.size() > platform::kReplayFileCapBytes) return Err("Replay payload is empty or too large");
        GEODE_UNWRAP_INTO(auto normalized, normalizeName(name));
        GEODE_UNWRAP_INTO(auto directory, replayDirectory());
        const auto path = directory / normalized;
        const auto temporaryName = normalized + ".tmp";
        const auto temporaryPath = directory / temporaryName;
        GEODE_UNWRAP_INTO(auto file, asp::fs::File::create(temporaryPath));
        auto writeResult = file.writeAll(json);
        file.close();
        if (writeResult.isErr()) {
            (void)asp::fs::removeFile(temporaryPath);
            return Err(fmt::format("Cannot write replay temporary file: {}", writeResult.unwrapErr()));
        }
        auto renameResult = asp::fs::rename(temporaryPath, path);
        if (renameResult.isErr()) {
            (void)asp::fs::removeFile(temporaryPath);
            return Err(fmt::format("Cannot finalize replay export: {}", renameResult.unwrapErr()));
        }
        ILL_LOG_INFO("Exported replay '{}' atomically ({} bytes)", normalized, json.size());
        return Ok();
    }

    Result<ReplayData> JsonReplayManager::loadFile(std::string_view name) {
        ILL_LOG_INFO("Loading replay '{}'", name);
        GEODE_UNWRAP_INTO(auto json, readFile(name));
        auto result = parse(json);
        if (result.isErr()) {
            ILL_LOG_ERROR("Replay import rejected for '{}': {}", name, result.unwrapErr());
            return Err(result.unwrapErr());
        }
        return Ok(result.unwrap());
    }

    Result<> JsonReplayManager::saveFile(std::string_view name, ReplayData const& replay) {
        ILL_LOG_INFO("Preparing replay export '{}': {} inputs", name, replay.inputs.size());
        GEODE_UNWRAP_INTO(auto json, serialize(replay));
        return writeFile(name, json);
    }
}
