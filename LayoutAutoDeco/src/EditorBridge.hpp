#pragma once

// Everything that touches the live editor lives here, so the generator and
// the deco engine stay plain C++.

#include <Geode/Geode.hpp>

#include "core/AutoDeco.hpp"
#include "core/GDObject.hpp"

#include <vector>

namespace lad::bridge {

// Reads every object in the editor, in level-string coordinates.
// maxX receives the x of the right-most object (0 for an empty level).
std::vector<LevelObject> readObjects(LevelEditorLayer* editor, double* maxX);

// Adds objects to the level as one undoable action. Returns how many were made.
int addObjects(LevelEditorLayer* editor, std::vector<GDObject> const& objects);

// Deletes (undoably) every object in a group. Returns how many were deleted.
int deleteGroup(LevelEditorLayer* editor, int group);

// Deletes (undoably) every object in the level. Returns how many were deleted.
int deleteAll(LevelEditorLayer* editor);

// Sets the level's starting colors for the given channels.
void applyColors(LevelEditorLayer* editor, std::vector<ColorSetting> const& colors);

int objectCount(LevelEditorLayer* editor);

} // namespace lad::bridge
