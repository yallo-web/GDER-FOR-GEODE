#include "gder/BetterEdit.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace gder::better_edit {

HistoryStack::HistoryStack(size_t maxDepth) : m_maxDepth(std::max<size_t>(1, maxDepth)) {}

void HistoryStack::push(EditorCommand cmd) {
    if (m_cursor < m_commands.size()) {
        m_commands.erase(m_commands.begin() + static_cast<std::ptrdiff_t>(m_cursor), m_commands.end());
    }
    m_commands.push_back(std::move(cmd));
    if (m_commands.size() > m_maxDepth) {
        m_commands.erase(m_commands.begin());
    }
    m_cursor = m_commands.size();
}

const EditorCommand* HistoryStack::undo() {
    if (!canUndo()) return nullptr;
    --m_cursor;
    return &m_commands[m_cursor];
}

const EditorCommand* HistoryStack::redo() {
    if (!canRedo()) return nullptr;
    const EditorCommand* cmd = &m_commands[m_cursor];
    ++m_cursor;
    return cmd;
}

void HistoryStack::clear() {
    m_commands.clear();
    m_cursor = 0;
}

std::vector<std::string> HistoryStack::recentLabels(size_t maxItems) const {
    std::vector<std::string> out;
    size_t start = m_cursor > maxItems ? m_cursor - maxItems : 0;
    for (size_t i = start; i < m_cursor; ++i) {
        out.push_back(m_commands[i].label);
    }
    return out;
}

std::vector<EditorObjectState> EditorTools::massSelectByBox(
    const std::vector<EditorObjectState>& all,
    float minX, float minY, float maxX, float maxY
) {
    if (minX > maxX) std::swap(minX, maxX);
    if (minY > maxY) std::swap(minY, maxY);
    std::vector<EditorObjectState> out;
    for (const auto& obj : all) {
        if (obj.x >= minX && obj.x <= maxX && obj.y >= minY && obj.y <= maxY) {
            out.push_back(obj);
        }
    }
    return out;
}

std::vector<EditorObjectState> EditorTools::searchObjects(
    const std::vector<EditorObjectState>& all,
    int32_t objectIdFilter,
    int32_t groupFilter,
    int32_t layerFilter
) {
    std::vector<EditorObjectState> out;
    for (const auto& obj : all) {
        if (objectIdFilter > 0 && obj.objectId != objectIdFilter) continue;
        if (layerFilter >= 0 && obj.editorLayer != layerFilter) continue;
        if (groupFilter > 0) {
            if (std::find(obj.groups.begin(), obj.groups.end(), groupFilter) == obj.groups.end()) {
                continue;
            }
        }
        out.push_back(obj);
    }
    return out;
}

void EditorTools::moveGroup(std::vector<EditorObjectState>& selection, float dx, float dy) {
    for (auto& obj : selection) {
        obj.x += dx;
        obj.y += dy;
    }
}

void EditorTools::scaleGroup(std::vector<EditorObjectState>& selection, float factor, float anchorX, float anchorY) {
    for (auto& obj : selection) {
        obj.x = anchorX + (obj.x - anchorX) * factor;
        obj.y = anchorY + (obj.y - anchorY) * factor;
        obj.scaleX *= factor;
        obj.scaleY *= factor;
    }
}

void EditorTools::rotateGroup(std::vector<EditorObjectState>& selection, float degrees, float anchorX, float anchorY) {
    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    const float rad = degrees * kDegToRad;
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    for (auto& obj : selection) {
        const float dx = obj.x - anchorX;
        const float dy = obj.y - anchorY;
        obj.x = anchorX + dx * c - dy * s;
        obj.y = anchorY + dx * s + dy * c;
        obj.rotation += degrees;
    }
}

void EditorTools::alignSelection(std::vector<EditorObjectState>& selection, AlignMode mode) {
    if (selection.empty()) return;
    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float minY = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::lowest();
    for (const auto& o : selection) {
        minX = std::min(minX, o.x);
        maxX = std::max(maxX, o.x);
        minY = std::min(minY, o.y);
        maxY = std::max(maxY, o.y);
    }
    const float midX = (minX + maxX) * 0.5f;
    const float midY = (minY + maxY) * 0.5f;

    for (auto& o : selection) {
        switch (mode) {
            case AlignMode::Left: o.x = minX; break;
            case AlignMode::CenterX: o.x = midX; break;
            case AlignMode::Right: o.x = maxX; break;
            case AlignMode::Bottom: o.y = minY; break;
            case AlignMode::CenterY: o.y = midY; break;
            case AlignMode::Top: o.y = maxY; break;
        }
    }
}

void EditorTools::assignGroupId(std::vector<EditorObjectState>& selection, int32_t groupId, bool add) {
    if (groupId <= 0) return;
    for (auto& o : selection) {
        auto it = std::find(o.groups.begin(), o.groups.end(), groupId);
        if (add) {
            if (it == o.groups.end()) o.groups.push_back(groupId);
        } else {
            if (it != o.groups.end()) o.groups.erase(it);
        }
    }
}

} // namespace gder::better_edit
