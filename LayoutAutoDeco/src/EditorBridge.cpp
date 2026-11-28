#include "EditorBridge.hpp"

#include <Geode/binding/ColorAction.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GJEffectManager.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>

using namespace geode::prelude;

namespace lad::bridge {

namespace {

// Finds the value of a key in a GD object string ("1,8,2,45,3,15,...").
bool findKey(std::string_view save, std::string_view key, double& out) {
    size_t pos = 0;
    while (pos < save.size()) {
        size_t keyEnd = save.find(',', pos);
        if (keyEnd == std::string_view::npos) return false;
        size_t valueEnd = save.find(',', keyEnd + 1);
        if (valueEnd == std::string_view::npos) valueEnd = save.size();
        std::string_view k = save.substr(pos, keyEnd - pos);
        std::string_view v = save.substr(keyEnd + 1, valueEnd - keyEnd - 1);
        if (k == key) {
            double value = 0.0;
            auto res = std::from_chars(v.data(), v.data() + v.size(), value);
            if (res.ec != std::errc()) return false;
            out = value;
            return true;
        }
        pos = valueEnd + 1;
    }
    return false;
}

// The editor keeps objects 90 units higher than the level string does (the
// ground is drawn at y = 90). Work the offset out from a real object instead
// of trusting that number blindly.
double computeYOffset(LevelEditorLayer* editor, CCArray* objects) {
    constexpr double fallback = 90.0;
    for (auto obj : CCArrayExt<GameObject*>(objects)) {
        if (!obj) continue;
        std::string save = obj->getSaveString(editor);
        double y = 0.0;
        if (!findKey(save, "3", y)) return fallback;
        double offset = obj->m_positionY - y;
        if (offset < 0.0 || offset > 200.0) return fallback;
        return offset;
    }
    return fallback;
}

void setColor(GJEffectManager* manager, ColorSetting const& setting) {
    if (!manager) return;
    ColorAction* action = manager->getColorAction(setting.channel);
    if (!action) {
        manager->setColorAction(ColorAction::create(), setting.channel);
        action = manager->getColorAction(setting.channel);
        if (!action) return;
    }
    cocos2d::ccColor3B color{setting.color.r, setting.color.g, setting.color.b};
    action->m_color = color;
    action->m_fromColor = color;
    action->m_toColor = color;
    action->m_blending = setting.blending;
    action->m_playerColor = -1;
    action->m_copyID = 0;
    action->m_fromOpacity = setting.opacity;
    action->m_toOpacity = setting.opacity;
    action->m_currentOpacity = setting.opacity;
}

int deleteObjects(LevelEditorLayer* editor, CCArray* toDelete) {
    int count = static_cast<int>(toDelete->count());
    if (count == 0) return 0;
    EditorUI* ui = editor->m_editorUI;
    if (ui) {
        // going through the selection keeps it undoable, like pressing delete
        ui->deselectAll();
        ui->selectObjects(toDelete, true);
        ui->onDeleteSelected(nullptr);
        ui->deselectAll();
        ui->updateButtons();
    } else {
        for (auto obj : CCArrayExt<GameObject*>(toDelete)) {
            editor->removeObject(obj, true);
        }
    }
    return count;
}

} // namespace

std::vector<LevelObject> readObjects(LevelEditorLayer* editor, double* maxX) {
    std::vector<LevelObject> out;
    if (maxX) *maxX = 0.0;
    if (!editor || !editor->m_objects) return out;

    double yOffset = computeYOffset(editor, editor->m_objects);
    out.reserve(editor->m_objects->count());
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!obj) continue;
        LevelObject lo;
        lo.id = obj->m_objectID;
        lo.type = static_cast<int>(obj->m_objectType);
        lo.x = obj->m_positionX;
        lo.y = obj->m_positionY - yOffset;
        lo.scaleX = obj->m_scaleX;
        lo.scaleY = obj->m_scaleY;
        lo.isOurDeco = obj->belongsToGroup(kDecoGroup);
        if (maxX && !lo.isOurDeco) *maxX = std::max(*maxX, lo.x);
        out.push_back(lo);
    }
    return out;
}

int addObjects(LevelEditorLayer* editor, std::vector<GDObject> const& objects) {
    if (!editor || objects.empty()) return 0;
    std::string str = toObjectsString(objects);
    CCArray* created = editor->createObjectsFromString(str, false, false);
    if (auto ui = editor->m_editorUI) {
        ui->updateButtons();
        ui->updateObjectInfoLabel();
    }
    return created ? static_cast<int>(created->count()) : 0;
}

int deleteGroup(LevelEditorLayer* editor, int group) {
    if (!editor || !editor->m_objects) return 0;
    auto toDelete = CCArray::create();
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj && obj->belongsToGroup(group)) toDelete->addObject(obj);
    }
    return deleteObjects(editor, toDelete);
}

int deleteAll(LevelEditorLayer* editor) {
    if (!editor || !editor->m_objects) return 0;
    auto toDelete = CCArray::create();
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj) toDelete->addObject(obj);
    }
    return deleteObjects(editor, toDelete);
}

void applyColors(LevelEditorLayer* editor, std::vector<ColorSetting> const& colors) {
    if (!editor) return;
    GJEffectManager* startColors = editor->m_levelSettings ? editor->m_levelSettings->m_effectManager : nullptr;
    for (auto const& c : colors) {
        // the level's saved start colors...
        setColor(startColors, c);
        // ...and what the editor is showing right now
        setColor(editor->m_effectManager, c);
    }
    editor->updateLevelColors();
    editor->levelSettingsUpdated();
}

int objectCount(LevelEditorLayer* editor) {
    if (!editor || !editor->m_objects) return 0;
    return static_cast<int>(editor->m_objects->count());
}

} // namespace lad::bridge
