#include "GeneratePopup.hpp"

#include "../EditorBridge.hpp"
#include "../core/Rng.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/EditorPauseLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Notification.hpp>

#include <chrono>
#include <cctype>

using namespace geode::prelude;

namespace lad {

namespace {

std::vector<std::string> modeNames() {
    std::vector<std::string> out;
    for (int i = 0; i < kGameModeCount; i++) out.push_back(gameModeName(static_cast<GameMode>(i)));
    return out;
}

std::vector<std::string> difficultyNames() {
    std::vector<std::string> out;
    for (int i = 0; i < kDifficultyCount; i++) out.push_back(difficultyName(static_cast<Difficulty>(i)));
    return out;
}

std::vector<std::string> lengthNames() {
    std::vector<std::string> out;
    for (int i = 0; i < kLengthCount; i++) out.push_back(lengthName(i));
    return out;
}

std::vector<std::string> speedNames() {
    std::vector<std::string> out;
    for (int i = 0; i < kSpeedCount; i++) out.push_back(speedName(i));
    return out;
}

bool isNumber(std::string const& s) {
    if (s.empty() || s.size() > 18) return false;
    for (char c : s) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    return true;
}

} // namespace

GeneratePopup* GeneratePopup::create(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor) {
    auto ret = new GeneratePopup();
    if (ret->init(pauseLayer, editor)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GeneratePopup::init(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor) {
    if (!Popup::init(380.f, 272.f)) return false;

    m_pauseLayer = pauseLayer;
    m_editor = editor;
    this->setTitle("Generate Layout");

    auto mod = Mod::get();
    constexpr float rowWidth = 340.f;

    m_mode = OptionRow::create("Which game mode?", modeNames(),
        mod->getSavedValue<int>("gen-mode", 0), rowWidth);
    m_mainLayer->addChildAtPosition(m_mode, Anchor::Top, {0.f, -56.f});

    m_difficulty = OptionRow::create("How hard?", difficultyNames(),
        mod->getSavedValue<int>("gen-difficulty", 1), rowWidth);
    m_mainLayer->addChildAtPosition(m_difficulty, Anchor::Top, {0.f, -86.f});

    m_length = OptionRow::create("How long?", lengthNames(),
        mod->getSavedValue<int>("gen-length", 1), rowWidth);
    m_mainLayer->addChildAtPosition(m_length, Anchor::Top, {0.f, -116.f});

    m_speed = OptionRow::create("How fast?", speedNames(),
        mod->getSavedValue<int>("gen-speed", 1), rowWidth);
    m_mainLayer->addChildAtPosition(m_speed, Anchor::Top, {0.f, -146.f});

    // seed
    auto seedLabel = Label::create("Seed (optional):", "bigFont.fnt");
    seedLabel->setAnchorPoint({0.f, 0.5f});
    seedLabel->setScale(0.42f);
    m_mainLayer->addChildAtPosition(seedLabel, Anchor::Top, {-rowWidth / 2.f + 4.f, -178.f});

    m_seedInput = TextInput::create(150.f, "random", "bigFont.fnt");
    m_seedInput->setCommonFilter(CommonFilter::Any);
    m_seedInput->setMaxCharCount(24);
    m_seedInput->setScale(0.8f);
    m_mainLayer->addChildAtPosition(m_seedInput, Anchor::Top, {rowWidth / 2.f - 80.f, -178.f});

    // clear level toggle
    m_clearToggle = Toggler::createWithStandardSprites(0.6f);
    m_mainLayer->addChildAtPosition(m_clearToggle, Anchor::Top, {-rowWidth / 2.f + 16.f, -208.f});
    auto clearLabel = Label::create("Clear the level first (otherwise it's added at the end)", "bigFont.fnt");
    clearLabel->setAnchorPoint({0.f, 0.5f});
    clearLabel->setLimitLabelWidth(rowWidth - 40.f, 0.32f, 0.1f);
    m_mainLayer->addChildAtPosition(clearLabel, Anchor::Top, {-rowWidth / 2.f + 34.f, -208.f});

    auto goSprite = ButtonSprite::create("Generate!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
    auto goBtn = Button::createWithNode(goSprite, [this](Button*) { this->onGenerate(); });
    goBtn->setScale(0.85f);
    m_mainLayer->addChildAtPosition(goBtn, Anchor::Bottom, {0.f, 26.f});

    return true;
}

void GeneratePopup::onGenerate() {
    if (!m_editor) return;

    GenOptions options;
    options.mode = static_cast<GameMode>(m_mode->getIndex());
    options.difficulty = static_cast<Difficulty>(m_difficulty->getIndex());
    options.length = m_length->getIndex();
    options.speed = m_speed->getIndex();

    // seed: a number is used as-is, any other text is hashed, empty = random
    std::string seedText = m_seedInput->getString();
    std::string seedLabel;
    if (seedText.empty()) {
        auto now = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        uint64_t seed = (hashString(std::to_string(now)) % 999999) + 1;
        options.seed = seed;
        seedLabel = std::to_string(seed);
    } else if (isNumber(seedText)) {
        options.seed = std::stoull(seedText);
        seedLabel = seedText;
    } else {
        options.seed = hashString(seedText);
        seedLabel = seedText;
    }

    auto mod = Mod::get();
    mod->setSavedValue<int>("gen-mode", m_mode->getIndex());
    mod->setSavedValue<int>("gen-difficulty", m_difficulty->getIndex());
    mod->setSavedValue<int>("gen-length", m_length->getIndex());
    mod->setSavedValue<int>("gen-speed", m_speed->getIndex());

    bool clearFirst = m_clearToggle->isToggled();
    int existing = bridge::objectCount(m_editor);

    if (clearFirst && existing > 0) {
        Ref<GeneratePopup> self = this;
        createQuickPopup(
            "Clear level?",
            fmt::format("This deletes all <cy>{}</c> objects before generating. You can undo it with the editor's undo button.", existing),
            "Cancel", "Clear",
            [self, options, seedLabel](FLAlertLayer*, bool clear) {
                if (clear) self->runGeneration(options, true, seedLabel);
            }
        );
        return;
    }
    this->runGeneration(options, false, seedLabel);
}

void GeneratePopup::runGeneration(GenOptions options, bool clearFirst, std::string const& seedLabel) {
    Ref<GeneratePopup> keepAlive = this; // onClose below may release us
    LevelEditorLayer* editor = m_editor;
    if (!editor) return;

    if (clearFirst) bridge::deleteAll(editor);

    double maxX = 0.0;
    bridge::readObjects(editor, &maxX);
    options.startX = maxX;

    GenResult result = generateLayout(options);
    int made = bridge::addObjects(editor, result.objects);

    std::string modes;
    if (options.mode == GameMode::Mixed) {
        for (size_t i = 0; i < result.sections.size(); i++) {
            if (i) modes += ", ";
            modes += gameModeName(result.sections[i]);
        }
    } else {
        modes = gameModeName(options.mode);
    }
    log::info("Generated layout: {} objects, {:.1f}s, seed {}, sections: {}", made, result.seconds, seedLabel, modes);

    std::string message = fmt::format("Generated {} objects (~{:.0f}s). Seed: {}", made, result.seconds, seedLabel);
    if (made == 0) {
        Notification::create("Couldn't add the layout (object limit reached?)", NotificationIcon::Error)->show();
    } else {
        Notification::create(message, NotificationIcon::Success)->show();
    }

    // close this popup and the pause menu so the new layout is visible
    Ref<EditorPauseLayer> pause = m_pauseLayer;
    this->onClose(nullptr);
    if (pause) pause->onResume(nullptr);
}

} // namespace lad
