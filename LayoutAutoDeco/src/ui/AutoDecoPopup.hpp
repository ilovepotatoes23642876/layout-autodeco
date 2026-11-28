#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Toggler.hpp>

#include "OptionRow.hpp"

namespace lad {

// "Auto Deco": asks for a theme, then decorates the level to match it.
class AutoDecoPopup : public geode::Popup {
public:
    static AutoDecoPopup* create(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor);

protected:
    bool init(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor);
    void onDecorate();

    geode::Ref<EditorPauseLayer> m_pauseLayer;
    LevelEditorLayer* m_editor = nullptr;
    geode::TextInput* m_themeInput = nullptr;
    OptionRow* m_preset = nullptr;
    OptionRow* m_amount = nullptr;
    geode::Toggler* m_colorsToggle = nullptr;
    geode::Toggler* m_glowToggle = nullptr;
};

} // namespace lad
