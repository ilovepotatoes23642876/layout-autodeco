#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <functional>
#include <string>
#include <vector>

namespace lad {

// One "question" row in a popup: a label on the left and a  < value >
// picker on the right.
class OptionRow : public cocos2d::CCNode {
public:
    static OptionRow* create(std::string const& question, std::vector<std::string> values, int index, float width);

    int getIndex() const { return m_index; }
    void setIndex(int index);
    void setOnChange(std::function<void(int)> callback) { m_onChange = std::move(callback); }

protected:
    bool initRow(std::string const& question, std::vector<std::string> values, int index, float width);
    void step(int delta);
    void refresh();

    std::vector<std::string> m_values;
    int m_index = 0;
    geode::Label* m_valueLabel = nullptr;
    std::function<void(int)> m_onChange;
};

} // namespace lad
