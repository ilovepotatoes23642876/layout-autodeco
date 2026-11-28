// Layout Generator + Auto Deco
//
// Adds two buttons to the editor's pause menu (press Escape in the editor):
//   * Gen Layout - answer a few questions and get a playable layout
//   * Auto Deco  - type a theme and the level gets decorated to match

#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>

#include "ui/AutoDecoPopup.hpp"
#include "ui/GeneratePopup.hpp"

using namespace geode::prelude;

class $modify(LADEditorPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;

        auto genSprite = ButtonSprite::create("Gen Layout", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        genSprite->setScale(0.6f);
        auto genButton = CCMenuItemSpriteExtra::create(
            genSprite, this, menu_selector(LADEditorPauseLayer::onGenerateLayout)
        );
        genButton->setID("generate-layout-button"_spr);

        auto decoSprite = ButtonSprite::create("Auto Deco", "goldFont.fnt", "GJ_button_02.png", 0.8f);
        decoSprite->setScale(0.6f);
        auto decoButton = CCMenuItemSpriteExtra::create(
            decoSprite, this, menu_selector(LADEditorPauseLayer::onAutoDeco)
        );
        decoButton->setID("auto-deco-button"_spr);

        // Node IDs (a standard Geode mod) gives the pause menu a "top-menu"
        // meant for mod buttons. Use it when it's there, otherwise make our own.
        if (auto topMenu = this->getChildByID("top-menu")) {
            topMenu->addChild(genButton);
            topMenu->addChild(decoButton);
            topMenu->updateLayout();
        } else {
            auto winSize = CCDirector::get()->getWinSize();
            auto menu = CCMenu::create();
            menu->setID("layout-autodeco-menu"_spr);
            menu->setPosition({winSize.width / 2.f, winSize.height - 22.f});
            genButton->setPosition({-62.f, 0.f});
            decoButton->setPosition({62.f, 0.f});
            menu->addChild(genButton);
            menu->addChild(decoButton);
            this->addChild(menu, 10);
        }
        return true;
    }

    void onGenerateLayout(CCObject*) {
        if (!m_editorLayer) return;
        if (auto popup = lad::GeneratePopup::create(this, m_editorLayer)) popup->show();
    }

    void onAutoDeco(CCObject*) {
        if (!m_editorLayer) return;
        if (auto popup = lad::AutoDecoPopup::create(this, m_editorLayer)) popup->show();
    }
};
