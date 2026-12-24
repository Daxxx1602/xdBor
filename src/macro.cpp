#include "includes.hpp"
#include "ui/record_layer.hpp"
#include "ui/game_ui.hpp"

#include <Geode/modify/PlayLayer.hpp>

#include <array>
#include <bit>
#include <cstring>
#include <algorithm>
#include <limits>
#include <optional>
#include <span>
#include <map>

namespace {

class GDR2Reader {
public:
    explicit GDR2Reader(std::span<std::uint8_t const> data) : m_data(data) {}

    size_t remainingEstimate() const { return m_data.size(); }

    bool readBytes(void* out, size_t size) {
        if (size > m_data.size()) return false;
        std::memcpy(out, m_data.data(), size);
        m_data = m_data.subspan(size);
        return true;
    }

    bool skip(size_t size) {
        if (size > m_data.size()) return false;
        m_data = m_data.subspan(size);
        return true;
    }

    template <typename T>
    bool readVarint(T& out) {
        static_assert(std::is_integral_v<T>);
        uint64_t value = 0;
        int shift = 0;
        while (true) {
            if (m_data.empty() || shift > 63) return false;
            uint8_t byte = m_data.front();
            m_data = m_data.subspan(1);
            if (shift == 63 && (byte & 0x7e) != 0) return false;
            value |= static_cast<uint64_t>(byte & 0x7f) << shift;
            if ((byte & 0x80) == 0) break;
            shift += 7;
        }
        if (value > static_cast<uint64_t>(std::numeric_limits<T>::max())) return false;
        out = static_cast<T>(value);
        return true;
    }

    template <typename T>
    bool readBE(T& out) {
        std::array<uint8_t, sizeof(T)> bytes{};
        if (!readBytes(bytes.data(), bytes.size())) return false;
        if constexpr (std::endian::native == std::endian::little)
            std::reverse(bytes.begin(), bytes.end());
        std::memcpy(&out, bytes.data(), sizeof(T));
        return true;
    }

    bool readBool(bool& out) {
        uint8_t value = 0;
        if (!readVarint(value)) return false;
        out = value != 0;
        return true;
    }

    bool readString(std::string& out) {
        uint64_t size = 0;
        if (!readVarint(size) || size > m_data.size()) return false;
        out.assign(reinterpret_cast<char const*>(m_data.data()), static_cast<size_t>(size));
        m_data = m_data.subspan(static_cast<size_t>(size));
        return true;
    }

private:
    std::span<uint8_t const> m_data;
};

class GDR2Writer {
public:
    void writeVarint(uint64_t value) {
        while (value >= 0x80) {
            m_data.push_back(static_cast<uint8_t>(value) | 0x80);
            value >>= 7;
        }
        m_data.push_back(static_cast<uint8_t>(value));
    }

    void writeString(std::string const& value) {
        writeVarint(value.size());
        m_data.insert(m_data.end(), value.begin(), value.end());
    }

    template <typename T>
    void writeBE(T value) {
        std::array<uint8_t, sizeof(T)> bytes{};
        std::memcpy(bytes.data(), &value, sizeof(T));
        if constexpr (std::endian::native == std::endian::little)
            std::reverse(bytes.begin(), bytes.end());
        m_data.insert(m_data.end(), bytes.begin(), bytes.end());
    }

    void writeBool(bool value) { writeVarint(value ? 1 : 0); }
    void writeBytes(std::vector<uint8_t> const& bytes) {
        m_data.insert(m_data.end(), bytes.begin(), bytes.end());
    }
    void writeBytes(char const* bytes, size_t size) {
        m_data.insert(m_data.end(), bytes, bytes + size);
    }
    std::vector<uint8_t> const& data() const { return m_data; }
    std::vector<uint8_t> take() { return std::move(m_data); }

private:
    std::vector<uint8_t> m_data;
};

std::vector<uint8_t> exportGDR2(Macro const& macro) {
    GDR2Writer writer;
    writer.writeBytes("GDR", 3);
    writer.writeVarint(2);
    writer.writeString(""); // No per-input extension tag.
    writer.writeString(macro.author);
    writer.writeString(macro.description);
    writer.writeBE(macro.duration);

    int gameVersion = macro.gameVersion >= 1000.f
        ? static_cast<int>(std::lround(macro.gameVersion))
        : static_cast<int>(std::lround(macro.gameVersion * 10000.f));
    writer.writeVarint(static_cast<uint64_t>(std::max(gameVersion, 0)));
    writer.writeBE(static_cast<double>(macro.framerate));
    writer.writeVarint(std::min<uint64_t>(static_cast<uint64_t>(macro.seed), static_cast<uint64_t>(std::numeric_limits<int>::max())));
    writer.writeVarint(static_cast<uint64_t>(std::max(macro.coins, 0)));
    writer.writeBool(macro.ldm);
    writer.writeBool(macro.platformer);
    writer.writeString(macro.botInfo.name);

    int botVersion = 1;
    std::string version = macro.botInfo.version;
    if (!version.empty() && version.front() == 'v')
        version.erase(version.begin());
    auto versionParts = splitByChar(version, '.');
    if (versionParts.size() >= 3) {
        try {
            botVersion = std::stoi(versionParts[0]) * 1000 +
                         std::stoi(versionParts[1]) * 100 +
                         std::stoi(versionParts[2]);
        } catch (...) {
            botVersion = 1;
        }
    }
    writer.writeVarint(static_cast<uint64_t>(std::max(botVersion, 0)));
    writer.writeVarint(static_cast<uint64_t>(macro.levelInfo.id));
    writer.writeString(macro.levelInfo.name);

    // xdBot's replay-level extension: frame count followed by exact P1/P2
    // position, rotation and rotation-validity values for every saved frame.
    GDR2Writer replayExtension;
    replayExtension.writeVarint(macro.frameFixes.size());
    for (auto const& fix : macro.frameFixes) {
        replayExtension.writeVarint(static_cast<uint64_t>(std::max(fix.frame - 1, 0)));
        replayExtension.writeBE(fix.p1.pos.x);
        replayExtension.writeBE(fix.p1.pos.y);
        replayExtension.writeBE(fix.p1.rotation);
        replayExtension.writeBool(fix.p1.rotate);
        replayExtension.writeBE(fix.p2.pos.x);
        replayExtension.writeBE(fix.p2.pos.y);
        replayExtension.writeBE(fix.p2.rotation);
        replayExtension.writeBool(fix.p2.rotate);
    }
    writer.writeVarint(replayExtension.data().size());
    writer.writeBytes(replayExtension.data());

    writer.writeVarint(0); // Death frames are not tracked by this xdBot port.

    std::vector<input const*> player1Inputs;
    std::vector<input const*> player2Inputs;
    player1Inputs.reserve(macro.inputs.size());
    player2Inputs.reserve(macro.inputs.size());
    for (auto const& event : macro.inputs)
        (event.player2 ? player2Inputs : player1Inputs).push_back(&event);

    auto byFrame = [](input const* a, input const* b) { return a->frame < b->frame; };
    std::stable_sort(player1Inputs.begin(), player1Inputs.end(), byFrame);
    std::stable_sort(player2Inputs.begin(), player2Inputs.end(), byFrame);

    writer.writeVarint(macro.inputs.size());
    writer.writeVarint(player1Inputs.size());

    auto writeInputs = [&](std::vector<input const*> const& events) {
        uint64_t previousFrame = 0;
        for (auto const* event : events) {
            uint64_t frame = event->frame > 0 ? static_cast<uint64_t>(event->frame - 1) : 0;
            uint64_t delta = frame >= previousFrame ? frame - previousFrame : 0;
            uint64_t packed = macro.platformer
                ? ((delta << 3) | ((static_cast<uint64_t>(event->button) & 0x3) << 1) |
                   (event->down ? 1 : 0))
                : ((delta << 1) | (event->down ? 1 : 0));
            writer.writeVarint(packed);
            previousFrame = frame;
        }
    };
    writeInputs(player1Inputs);
    writeInputs(player2Inputs);

    return writer.take();
}

} // namespace

bool Macro::isGDR2Data(std::vector<uint8_t> const& data) {
    return data.size() >= 4 && data[0] == 'G' && data[1] == 'D' && data[2] == 'R';
}

std::optional<Macro> Macro::importGDR2(std::vector<uint8_t> const& data) {
    if (!isGDR2Data(data)) return std::nullopt;

    GDR2Reader reader(data);
    char magic[3]{};
    if (!reader.readBytes(magic, sizeof(magic))) return std::nullopt;

    uint64_t formatVersion = 0;
    if (!reader.readVarint(formatVersion) || formatVersion != 2) return std::nullopt;

    Macro macro;
    std::string inputTag;
    int gameVersion = 0;
    double framerate = 240.0;
    int replaySeed = 0;

    if (!reader.readString(inputTag) ||
        !reader.readString(macro.author) ||
        !reader.readString(macro.description) ||
        !reader.readBE(macro.duration) ||
        !reader.readVarint(gameVersion) ||
        !reader.readBE(framerate) ||
        !reader.readVarint(replaySeed) ||
        !reader.readVarint(macro.coins) ||
        !reader.readBool(macro.ldm))
        return std::nullopt;

    macro.gameVersion = static_cast<float>(gameVersion) / 10000.f;
    macro.framerate = static_cast<float>(framerate);
    static_cast<gdr::Replay<Macro, input>&>(macro).seed = replaySeed;
    macro.seed = static_cast<uintptr_t>(replaySeed);

    bool platformer = false;
    if (!reader.readBool(platformer) ||
        !reader.readString(macro.botInfo.name))
        return std::nullopt;

    int botVersion = 0;
    if (!reader.readVarint(botVersion) ||
        !reader.readVarint(macro.levelInfo.id) ||
        !reader.readString(macro.levelInfo.name))
        return std::nullopt;

    if (macro.botInfo.name == "xdBot" && botVersion >= 1000) {
        int major = botVersion / 1000;
        int minor = (botVersion / 100) % 10;
        int patch = botVersion % 100;
        macro.botInfo.version = fmt::format("v{}.{}.{}", major, minor, patch);
    } else {
        macro.botInfo.version = std::to_string(botVersion);
    }
    macro.platformer = platformer;

    uint64_t extensionSize = 0;
    if (!reader.readVarint(extensionSize) || extensionSize > reader.remainingEstimate())
        return std::nullopt;

    std::vector<uint8_t> replayExtension(static_cast<size_t>(extensionSize));
    if (extensionSize > 0 &&
        !reader.readBytes(replayExtension.data(), replayExtension.size()))
        return std::nullopt;

    // Slideglide's xdBot GDR2 files store the original xdBot frame-fix
    // snapshots in the replay-level extension (not in the per-input "Phys"
    // extension). Preserve those positions and rotations when importing.
    if (macro.botInfo.name == "xdBot" && !replayExtension.empty()) {
        GDR2Reader extensionReader(replayExtension);
        uint64_t frameFixCount = 0;
        bool validExtension = extensionReader.readVarint(frameFixCount) &&
            frameFixCount <= extensionReader.remainingEstimate() / 26;

        std::vector<gdr::FrameFix> parsedFrameFixes;
        if (validExtension)
            parsedFrameFixes.reserve(static_cast<size_t>(frameFixCount));

        for (uint64_t i = 0; validExtension && i < frameFixCount; ++i) {
            uint64_t frame = 0;
            gdr::FrameFix fix{};
            if (!extensionReader.readVarint(frame) ||
                frame >= static_cast<uint64_t>(std::numeric_limits<int>::max()) ||
                !extensionReader.readBE(fix.p1.pos.x) ||
                !extensionReader.readBE(fix.p1.pos.y) ||
                !extensionReader.readBE(fix.p1.rotation) ||
                !extensionReader.readBool(fix.p1.rotate) ||
                !extensionReader.readBE(fix.p2.pos.x) ||
                !extensionReader.readBE(fix.p2.pos.y) ||
                !extensionReader.readBE(fix.p2.rotation) ||
                !extensionReader.readBool(fix.p2.rotate)) {
                validExtension = false;
                break;
            }

            fix.frame = static_cast<int>(frame) + 1;
            parsedFrameFixes.push_back(fix);
        }

        // Unknown xdBot replay extensions should not prevent otherwise valid
        // inputs from loading. Only accept this extension if it parses fully.
        if (validExtension && extensionReader.remainingEstimate() == 0)
            macro.frameFixes = std::move(parsedFrameFixes);
    }

    uint64_t deathCount = 0;
    if (!reader.readVarint(deathCount)) return std::nullopt;
    for (uint64_t i = 0; i < deathCount; ++i) {
        uint64_t ignoredDeathFrameDelta = 0;
        if (!reader.readVarint(ignoredDeathFrameDelta)) return std::nullopt;
    }

    uint64_t inputCount = 0;
    uint64_t p1InputCount = 0;
    if (!reader.readVarint(inputCount) ||
        !reader.readVarint(p1InputCount) ||
        p1InputCount > inputCount ||
        inputCount > reader.remainingEstimate())
        return std::nullopt;

    macro.inputs.reserve(static_cast<size_t>(inputCount));
    uint64_t p1Frame = 0;
    uint64_t p2Frame = 0;
    const bool hasInputExtensions = !inputTag.empty();
    // GDR2's standard PhysicsInput extension ("Phys") stores a position and
    // rotation snapshot alongside each input. Merge the per-player snapshots
    // by frame so xdBot's existing frame-fix playback can apply them.
    std::map<int, gdr::FrameFix> physicsFrameFixes;

    for (uint64_t i = 0; i < inputCount; ++i) {
        uint64_t packed = 0;
        if (!reader.readVarint(packed)) return std::nullopt;

        bool player2 = i >= p1InputCount;
        uint64_t& frameBase = player2 ? p2Frame : p1Frame;
        uint64_t delta = platformer ? (packed >> 3) : (packed >> 1);
        int button = platformer ? static_cast<int>((packed >> 1) & 0b11) : 1;
        bool down = (packed & 1) != 0;
        const uint64_t maxInternalFrame = static_cast<uint64_t>(std::numeric_limits<int>::max()) - 1;
        if (frameBase > maxInternalFrame || delta > maxInternalFrame - frameBase)
            return std::nullopt;
        frameBase += delta;
        const int frame = static_cast<int>(frameBase) + 1;
        macro.inputs.emplace_back(frame, button, player2, down);

        if (hasInputExtensions) {
            uint64_t inputExtensionSize = 0;
            if (!reader.readVarint(inputExtensionSize) ||
                inputExtensionSize > reader.remainingEstimate())
                return std::nullopt;

            std::vector<uint8_t> extension(static_cast<size_t>(inputExtensionSize));
            if (inputExtensionSize > 0 &&
                !reader.readBytes(extension.data(), extension.size()))
                return std::nullopt;

            if (inputTag == "Phys") {
                GDR2Reader extensionReader(extension);
                float x = 0.f;
                float y = 0.f;
                float rotation = 0.f;
                double xVelocity = 0.0;
                double yVelocity = 0.0;
                if (!extensionReader.readBE(x) ||
                    !extensionReader.readBE(y) ||
                    !extensionReader.readBE(rotation) ||
                    !extensionReader.readBE(xVelocity) ||
                    !extensionReader.readBE(yVelocity))
                    return std::nullopt;

                auto [it, inserted] = physicsFrameFixes.try_emplace(frame);
                auto& fix = it->second;
                if (inserted) fix.frame = frame;

                auto& player = player2 ? fix.p2 : fix.p1;
                player.pos = cocos2d::CCPoint{x, y};
                player.rotation = rotation;
                player.rotate = true;
                player.xVelocity = xVelocity;
                player.yVelocity = yVelocity;
                player.hasVelocity = true;
            }
        }
    }

    // GDR2 stores all P1 inputs before all P2 inputs. Playback consumes a
    // single chronological stream, so merge the two players' events by frame.
    std::stable_sort(macro.inputs.begin(), macro.inputs.end(),
        [](input const& a, input const& b) { return a.frame < b.frame; });

    macro.frameFixes.reserve(physicsFrameFixes.size());
    for (auto const& [frame, fix] : physicsFrameFixes)
        macro.frameFixes.push_back(fix);

    std::stable_sort(macro.frameFixes.begin(), macro.frameFixes.end(),
        [](gdr::FrameFix const& a, gdr::FrameFix const& b) { return a.frame < b.frame; });

    macro.xdBotMacro = macro.botInfo.name == "xdBot";
    return macro;
}

void Macro::recordAction(int frame, int button, bool player2, bool hold) {
    PlayLayer* pl = PlayLayer::get();
    if (!pl) return;

    auto& g = Global::get();

    if (g.macro.inputs.empty())
        Macro::updateInfo(pl);

    if (g.tpsEnabled) g.macro.framerate = g.tps;

    if (Macro::flipControls())
      player2 = !player2;

    g.macro.inputs.push_back(input(frame, button, player2, hold));
}

void Macro::recordFrameFix(int frame, PlayerObject* p1, PlayerObject* p2) {
    float p1Rotation = p1->getRotation();
    float p2Rotation = p2->getRotation();

    while (p1Rotation < 0 || p1Rotation > 360)
      p1Rotation += p1Rotation < 0 ? 360.f : -360.f;
    
    while (p2Rotation < 0 || p2Rotation > 360)
      p2Rotation += p2Rotation < 0 ? 360.f : -360.f;

    Global::get().macro.frameFixes.push_back({
      frame,
      { p1->getPosition(), p1Rotation },
      { p2->getPosition(), p2Rotation }
    });
}

bool Macro::flipControls() {
    PlayLayer* pl = PlayLayer::get();
    if (!pl) return GameManager::get()->getGameVariable("0010");

    return pl->m_levelSettings->m_platformerMode ? false : GameManager::get()->getGameVariable("0010");
}

void Macro::autoSave(GJGameLevel* level, int number) {
    if (!level) level = PlayLayer::get() != nullptr ? PlayLayer::get()->m_level : nullptr;
    if (!level) return;

    std::string levelname = level->m_levelName;
    asp::fs::Path autoSavesPath = Mod::get()->getSettingValue<asp::fs::Path>("autosaves_folder");
    asp::fs::Path path = autoSavesPath / fmt::format("autosave_{}_{}", levelname, number);

    if (!autoSavesPath.exists()) return;

    std::string username = GJAccountManager::sharedState() != nullptr ? GJAccountManager::sharedState()->m_username : "";
    int result = Macro::save(username, fmt::format("AutoSave {} in level {}", number, levelname), path.string(), Macro::getDefaultFormat());

    if (result != 0)
        log::debug("Failed to autosave macro. ID: {}. Path: {}", result, path);
}

void Macro::tryAutosave(GJGameLevel* level, CheckpointObject* cp) {
    auto& g = Global::get();

    if (g.state != state::recording) return;
    if (!g.autosaveEnabled) return;
    if (!g.checkpoints.contains(cp)) return;
    if (g.checkpoints[cp].frame < g.lastAutoSaveFrame) return;

    asp::fs::Path autoSavesPath = g.mod->getSettingValue<asp::fs::Path>("autosaves_folder");

    if (!autoSavesPath.exists())
        return log::debug("Failed to access auto saves path.");

    std::string levelname = level->m_levelName;
    asp::fs::Path path = autoSavesPath / fmt::format("autosave_{}_{}", levelname, g.currentSession);
    for (auto const& extension : {".gdr2", ".gdr", ".gdr.json"}) {
        asp::fs::Path oldPath(path.string() + extension);
        if (asp::fs::exists(oldPath)) {
            if (auto res = asp::fs::remove(oldPath); res.isErr())
                log::warn("Failed to remove previous autosave");
        }
    }

    autoSave(level, g.currentSession);

}

void Macro::updateInfo(PlayLayer* pl) {
    if (!pl) return;

    auto& g = Global::get();

    GJGameLevel* level = pl->m_level;
    if (level->m_lowDetailModeToggled != g.macro.ldm)
        g.macro.ldm = level->m_lowDetailModeToggled;

    int id = level->m_levelID.value();
    if (id != g.macro.levelInfo.id)
        g.macro.levelInfo.id = id;

    std::string name = level->m_levelName;
    if (name != g.macro.levelInfo.name)
        g.macro.levelInfo.name = name;

    std::string author = GJAccountManager::sharedState()->m_username;
    if (g.macro.author != author)
        g.macro.author = author;

    if (g.macro.author == "")
        g.macro.author = "N/A";

    g.macro.platformer = pl->m_levelSettings->m_platformerMode;
    g.macro.gameVersion = GEODE_GD_VERSION;
    g.macro.botInfo.name = "xdBot";
    g.macro.botInfo.version = xdBotVersion;
    g.macro.xdBotMacro = true;
}

void Macro::updateTPS() {
    auto& g = Global::get();

    if (g.state != state::none && !g.macro.inputs.empty()) {
        g.previousTpsEnabled = g.tpsEnabled;
        g.previousTps = g.tps;

        g.tpsEnabled = g.macro.framerate != 240.f;
        if (g.tpsEnabled) g.tps = g.macro.framerate;

        g.mod->setSavedValue("macro_tps", g.tps);
        g.mod->setSavedValue("macro_tps_enabled", g.tpsEnabled);
        
    }
    else if (g.previousTps != 0.f) {
        g.tpsEnabled = g.previousTpsEnabled;
        g.tps = g.previousTps;
        g.previousTps = 0.f;
        g.mod->setSavedValue("macro_tps", g.tps);
        g.mod->setSavedValue("macro_tps_enabled", g.tpsEnabled);
    }

    if (g.layer) static_cast<RecordLayer*>(g.layer)->updateTPS();
}

MacroFormat Macro::getDefaultFormat() {
    std::string value = Mod::get()->getSettingValue<std::string>("default_save_format");
    if (value == "GDR2") return MacroFormat::GDR2;
    if (value == "JSON") return MacroFormat::JSON;
    return MacroFormat::GDR;
}

int Macro::save(std::string author, std::string desc, std::string path, bool json) {
    return save(std::move(author), std::move(desc), std::move(path),
                json ? MacroFormat::JSON : MacroFormat::GDR);
}

int Macro::save(std::string author, std::string desc, std::string path, MacroFormat format) {
    auto& g = Global::get();
    if (g.macro.inputs.empty()) return 31;

    std::string extension = format == MacroFormat::GDR2 ? ".gdr2" :
                            format == MacroFormat::JSON ? ".gdr.json" : ".gdr";

    int iterations = 0;
    while (asp::fs::exists(asp::fs::Path(path + extension))) {
        iterations++;
        if (iterations > 1) {
            int length = 3 + std::to_string(iterations - 1).length();
            path.erase(path.length() - length, length);
        }
        path += fmt::format(" ({})", std::to_string(iterations));
    }
    path += extension;

    log::debug("Saving macro to path: {}", path);
    g.macro.author = std::move(author);
    g.macro.description = std::move(desc);
    uint32_t finalFrame = g.macro.inputs.back().frame;
    if (format == MacroFormat::GDR2 && finalFrame > 0)
        --finalFrame;
    g.macro.duration = finalFrame / g.macro.framerate;

    auto nativePath = asp::fs::Path(path).nativeResult();
    if (nativePath.isErr())
        return 30;

    std::ofstream file(nativePath.unwrap(), std::ios::binary);
    if (!file)
        file.open(path, std::ios::binary);
    if (!file)
        return 20;

    std::vector<uint8_t> data = format == MacroFormat::GDR2
        ? exportGDR2(g.macro)
        : g.macro.exportData(format == MacroFormat::JSON);

    if (data.empty()) {
        file.close();
        return 23;
    }

    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!file) {
        file.close();
        return 21;
    }
    file.close();
    return 0;
}

bool Macro::loadXDFile(asp::fs::Path path) {

    Macro newMacro = Macro::XDtoGDR(path);
    if (newMacro.description == "fail")
        return false;

    Global::get().macro = newMacro;
    return true;
}

Macro Macro::XDtoGDR(asp::fs::Path path) {

    Macro newMacro;
    newMacro.author = "N/A";
    newMacro.description = "N/A";
    newMacro.gameVersion = GEODE_GD_VERSION;

    std::ifstream file(path.native());
    std::string line;

    if (!file.is_open()) {
        newMacro.description = "fail";
        return newMacro;
    }

    bool firstIt = true;
    bool andr = false;

    float fpsMultiplier = 1.f;

    while (std::getline(file, line)) {
        std::string item;
        std::stringstream ss(line);
        std::vector<std::string> action;

        while (std::getline(ss, item, '|'))
            action.push_back(item);

        if (action.size() < 4) {
            if (action[0] == "android")
                fpsMultiplier = 4.f;
            else {
                int fps = std::stoi(action[0]);
                fpsMultiplier = 240.f / fps;
            }

            continue;
        }

        int frame = static_cast<int>(round(std::stoi(action[0]) * fpsMultiplier));
        int button = std::stoi(action[2]);
        bool hold = action[1] == "1";
        bool player2 = action[3] == "1";
        bool posOnly = action[4] == "1";

        if (!posOnly)
            newMacro.inputs.push_back(input(frame, button, player2, hold));
        else {
            cocos2d::CCPoint p1Pos = ccp(std::stof(action[5]), std::stof(action[6]));
            cocos2d::CCPoint p2Pos = ccp(std::stof(action[11]), std::stof(action[12]));

            newMacro.frameFixes.push_back({ frame, {p1Pos, 0.f, false}, {p2Pos, 0.f, false} });
        }
    }

    file.close();

    return newMacro;

}

void Macro::resetVariables() {
    auto& g = Global::get();

    g.ignoreFrame = -1;
    g.ignoreJumpButton = -1;

    g.delayedFrameReleaseMain[0] = -1;
    g.delayedFrameReleaseMain[1] = -1;

    g.delayedFrameInput[0] = -1;
    g.delayedFrameInput[1] = -1;

    g.addSideHoldingMembers[0] = false;
    g.addSideHoldingMembers[1] = false;
    for (int x = 0; x < 2; x++) {
        for (int y = 0; y < 2; y++)
            g.delayedFrameRelease[x][y] = -1;
    }
}

void Macro::resetState(bool cp) {
    auto& g = Global::get();

    g.restart = false;
    g.state = state::none;

    if (!cp)
        g.checkpoints.clear();

    Interface::updateLabels();
    Interface::updateButtons();

    Macro::resetVariables();
}

void Macro::togglePlaying() {
    if (Global::hasIncompatibleMods()) return;

    auto& g = Global::get();
    
    if (g.layer) {
        static_cast<RecordLayer*>(g.layer)->playing->toggle(Global::get().state != state::playing);
        static_cast<RecordLayer*>(g.layer)->togglePlaying(nullptr);
    } else {
        RecordLayer* layer = RecordLayer::create();
        layer->togglePlaying(nullptr);
        layer->onClose(nullptr);
    }
}

void Macro::toggleRecording() {
    if (Global::hasIncompatibleMods()) return;
    
    auto& g = Global::get();
    
    if (g.layer) {
        static_cast<RecordLayer*>(g.layer)->recording->toggle(Global::get().state != state::recording);
        static_cast<RecordLayer*>(g.layer)->toggleRecording(nullptr);
    } else {
        RecordLayer* layer = RecordLayer::create();
        layer->toggleRecording(nullptr);
        layer->onClose(nullptr);
    }
}

bool Macro::shouldStep() {
    auto& g = Global::get();

    if (g.stepFrame) return true;
    if (Global::getCurrentFrame() == 0) return true;

    // if (g.ignoreFrame != -1) return true;
    // if (g.ignoreJumpButton != -1) return true;

    // if (g.delayedFrameReleaseMain[0] != -1) return true;
    // if (g.delayedFrameReleaseMain[1] != -1) return true;

    // if (g.delayedFrameInput[0] != -1) return true;
    // if (g.delayedFrameInput[1] != -1) return true;

    // for (int x = 0; x < 2; x++) {
    //     for (int y = 0; y < 2; y++) {
    //         if (g.delayedFrameRelease[x][y] != -1) return true;
    //     }
    // }

    return false;
}