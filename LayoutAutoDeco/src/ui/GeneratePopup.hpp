#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Toggler.hpp>

#include "../core/LevelGen.hpp"
#include "OptionRow.hpp"

namespace lad {

// "Generate Layout": asks a few questions, then builds the layout.
class GeneratePopup : public geode::Popup {
public:
    static GeneratePopup* create(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor);

protected:
    bool init(EditorPauseLayer* pauseLayer, LevelEditorLayer* editor);
    void onGenerate();
    void runGeneration(GenOptions options, bool clearFirst, std::string const& seedLabel);

    geode::Ref<EditorPauseLayer> m_pauseLayer;
    LevelEditorLayer* m_editor = nullptr;
    OptionRow* m_mode = nullptr;
    OptionRow* m_difficulty = nullptr;
    OptionRow* m_length = nullptr;
    OptionRow* m_speed = nullptr;
    geode::TextInput* m_seedInput = nullptr;
    geode::Toggler* m_clearToggle = nullptr;
};

} // namespace lad
