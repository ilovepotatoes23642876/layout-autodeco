#include "AutoDecoPopup.hpp"

#include "../EditorBridge.hpp"
#include "../core/AutoDeco.hpp"
#include "../core/Rng.hpp"
#include "../core/Theme.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/EditorPauseLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Notification.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace lad {

AutoDecoPopup* AutoDecoPopup::create(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor) {
    auto ret = new AutoDecoPopup();
    if (ret->init(pauseLayer, editor)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool AutoDecoPopup::init(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor) {
    if (!Popup::init(380.f, 268.f)) return false;

    m_pauseLayer = pauseLayer;
    m_editor = editor;
    this->setTitle("Auto Deco");

    auto mod = Mod::get();
    constexpr float rowWidth = 340.f;

    auto question = Label::create("What's the theme? Type anything:", "bigFont.fnt");
    question->setScale(0.42f);
    m_mainLayer->addChildAtPosition(question, Anchor::Top, {0.f, -52.f});

    m_themeInput = TextInput::create(300.f, "lava, icy cave, pink neon city...", "bigFont.fnt");
    m_themeInput->setCommonFilter(CommonFilter::Any);
    m_themeInput->setMaxCharCount(60);
    m_themeInput->setString(mod->getSavedValue<std::string>("deco-theme", ""));
    m_mainLayer->addChildAtPosition(m_themeInput, Anchor::Top, {0.f, -80.f});

    std::vector<std::string> presets = {"(type above)"};
    for (auto const& name : presetNames()) presets.push_back(name);
    m_preset = OptionRow::create("Or pick a preset:", presets, 0, rowWidth);
    m_preset->setOnChange([this, presets](int index) {
        if (index > 0) m_themeInput->setString(presets[static_cast<size_t>(index)]);
    });
    m_mainLayer->addChildAtPosition(m_preset, Anchor::Top, {0.f, -114.f});

    m_amount = OptionRow::create("How much deco?", {"Light", "Medium", "Heavy"},
        mod->getSavedValue<int>("deco-amount", 1), rowWidth);
    m_mainLayer->addChildAtPosition(m_amount, Anchor::Top, {0.f, -144.f});

    m_colorsToggle = Toggler::createWithStandardSprites(0.6f);
    m_colorsToggle->setToggled(mod->getSavedValue<bool>("deco-colors", true));
    m_mainLayer->addChildAtPosition(m_colorsToggle, Anchor::Top, {-rowWidth / 2.f + 16.f, -176.f});
    auto colorsLabel = Label::create("Recolor background, ground & blocks", "bigFont.fnt");
    colorsLabel->setAnchorPoint({0.f, 0.5f});
    colorsLabel->setLimitLabelWidth(rowWidth - 40.f, 0.34f, 0.1f);
    m_mainLayer->addChildAtPosition(colorsLabel, Anchor::Top, {-rowWidth / 2.f + 34.f, -176.f});

    m_glowToggle = Toggler::createWithStandardSprites(0.6f);
    m_glowToggle->setToggled(mod->getSavedValue<bool>("deco-glow", true));
    m_mainLayer->addChildAtPosition(m_glowToggle, Anchor::Top, {-rowWidth / 2.f + 16.f, -202.f});
    auto glowLabel = Label::create("Add glow around blocks", "bigFont.fnt");
    glowLabel->setAnchorPoint({0.f, 0.5f});
    glowLabel->setLimitLabelWidth(rowWidth - 40.f, 0.34f, 0.1f);
    m_mainLayer->addChildAtPosition(glowLabel, Anchor::Top, {-rowWidth / 2.f + 34.f, -202.f});

    auto note = Label::create("Running it again replaces the previous Auto Deco.", "chatFont.fnt");
    note->setScale(0.55f);
    note->setColor({190, 190, 190});
    m_mainLayer->addChildAtPosition(note, Anchor::Bottom, {0.f, 54.f});

    auto goSprite = ButtonSprite::create("Decorate!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
    auto goBtn = Button::createWithNode(goSprite, [this](Button*) { this->onDecorate(); });
    goBtn->setScale(0.85f);
    m_mainLayer->addChildAtPosition(goBtn, Anchor::Bottom, {0.f, 26.f});

    return true;
}

void AutoDecoPopup::onDecorate() {
    Ref<AutoDecoPopup> keepAlive = this; // onClose below may release us
    LevelEditorLayer* editor = m_editor;
    if (!editor) return;

    std::string text = m_themeInput->getString();
    if (text.empty() && m_preset->getIndex() > 0) {
        text = presetNames()[static_cast<size_t>(m_preset->getIndex() - 1)];
    }
    if (text.empty()) text = "classic";

    auto mod = Mod::get();
    mod->setSavedValue<std::string>("deco-theme", text);
    mod->setSavedValue<int>("deco-amount", m_amount->getIndex());
    mod->setSavedValue<bool>("deco-colors", m_colorsToggle->isToggled());
    mod->setSavedValue<bool>("deco-glow", m_glowToggle->isToggled());
    // each run gets a fresh seed so re-running gives a new arrangement
    int run = mod->getSavedValue<int>("deco-run", 0) + 1;
    mod->setSavedValue<int>("deco-run", run);

    ThemeMatch match = themeFromText(text);

    DecoOptions options;
    options.intensity = std::clamp(m_amount->getIndex() + match.intensityHint, 0, 2);
    options.glow = m_glowToggle->isToggled();
    options.recolor = m_colorsToggle->isToggled();
    options.seed = hashString(text) + static_cast<uint64_t>(run) * 0x9E3779B97F4A7C15ull;

    // remove the previous Auto Deco, then look at what's left
    int removed = bridge::deleteGroup(editor, kDecoGroup);
    std::vector<LevelObject> level = bridge::readObjects(editor, nullptr);

    DecoResult result = autoDecorate(level, match.theme, options);
    bridge::applyColors(editor, result.colors);
    int made = bridge::addObjects(editor, result.objects);

    log::info("Auto Deco '{}' -> theme {}: {} objects added, {} replaced, {} solid blocks",
        text, match.theme.name, made, removed, result.solidCells);

    if (result.solidCells == 0) {
        Notification::create(
            fmt::format("Theme: {}. Colors set, but there are no blocks to decorate yet - try Gen Layout first!", match.theme.name),
            NotificationIcon::Info, 4.f
        )->show();
    } else {
        Notification::create(
            fmt::format("Theme: {} - added {} deco objects", match.theme.name, made),
            NotificationIcon::Success
        )->show();
    }

    Ref<EditorPauseLayer> pause = m_pauseLayer;
    this->onClose(nullptr);
    if (pause) pause->onResume(nullptr);
}

} // namespace lad
