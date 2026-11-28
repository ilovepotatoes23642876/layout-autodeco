#include "OptionRow.hpp"

#include <Geode/ui/Button.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace lad {

OptionRow* OptionRow::create(std::string const& question, std::vector<std::string> values, int index, float width) {
    auto ret = new OptionRow();
    if (ret->initRow(question, std::move(values), index, width)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool OptionRow::initRow(std::string const& question, std::vector<std::string> values, int index, float width) {
    if (!CCNode::init()) return false;

    m_values = std::move(values);
    if (m_values.empty()) m_values.push_back("-");
    m_index = std::clamp(index, 0, static_cast<int>(m_values.size()) - 1);

    constexpr float height = 26.f;
    this->setContentSize({width, height});
    this->setAnchorPoint({0.5f, 0.5f});

    auto questionLabel = Label::create(question, "bigFont.fnt");
    questionLabel->setAnchorPoint({0.f, 0.5f});
    questionLabel->setLimitLabelWidth(width * 0.42f, 0.45f, 0.1f);
    questionLabel->setPosition({4.f, height / 2.f});
    this->addChild(questionLabel);

    float valueCenter = width - 80.f;

    auto leftSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    leftSpr->setScale(0.45f);
    auto leftBtn = Button::createWithNode(leftSpr, [this](Button*) { this->step(-1); });
    leftBtn->setPosition({valueCenter - 66.f, height / 2.f});
    this->addChild(leftBtn);

    auto rightSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    rightSpr->setFlipX(true);
    rightSpr->setScale(0.45f);
    auto rightBtn = Button::createWithNode(rightSpr, [this](Button*) { this->step(1); });
    rightBtn->setPosition({valueCenter + 66.f, height / 2.f});
    this->addChild(rightBtn);

    m_valueLabel = Label::create(m_values[static_cast<size_t>(m_index)], "goldFont.fnt");
    m_valueLabel->setPosition({valueCenter, height / 2.f});
    this->addChild(m_valueLabel);

    this->refresh();
    return true;
}

void OptionRow::setIndex(int index) {
    m_index = std::clamp(index, 0, static_cast<int>(m_values.size()) - 1);
    this->refresh();
}

void OptionRow::step(int delta) {
    int count = static_cast<int>(m_values.size());
    m_index = ((m_index + delta) % count + count) % count;
    this->refresh();
    if (m_onChange) m_onChange(m_index);
}

void OptionRow::refresh() {
    if (!m_valueLabel) return;
    m_valueLabel->setText(m_values[static_cast<size_t>(m_index)]);
    m_valueLabel->setLimitLabelWidth(104.f, 0.6f, 0.1f);
}

} // namespace lad
