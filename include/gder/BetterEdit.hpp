#pragma once

#include "gder/Types.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace gder::better_edit {

struct EditorObjectState {
    uint64_t uid = 0;
    int32_t objectId = 1;
    float x = 0.0f;
    float y = 0.0f;
    float rotation = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    int32_t editorLayer = 0;
    int32_t colorChannel = 0;
    std::vector<int32_t> groups;
    bool isTrigger = false;
    bool isPlatformerSpecific = false;
    int32_t lockedByPeerId = 0; // 0 = unlocked
};

struct EditorCommand {
    enum class Type {
        Add = 0,
        Delete = 1,
        Transform = 2,
        PropertyChange = 3
    };
    Type type = Type::Transform;
    std::string label;
    std::vector<EditorObjectState> before;
    std::vector<EditorObjectState> after;
};

class HistoryStack {
public:
    explicit HistoryStack(size_t maxDepth = 200);

    void push(EditorCommand cmd);
    bool canUndo() const noexcept { return m_cursor > 0; }
    bool canRedo() const noexcept { return m_cursor < m_commands.size(); }

    const EditorCommand* undo();
    const EditorCommand* redo();
    void clear();

    size_t undoCount() const noexcept { return m_cursor; }
    size_t redoCount() const noexcept { return m_commands.size() - m_cursor; }
    std::vector<std::string> recentLabels(size_t maxItems = 20) const;

private:
    size_t m_maxDepth;
    std::vector<EditorCommand> m_commands;
    size_t m_cursor = 0;
};

enum class AlignMode {
    Left = 0,
    CenterX = 1,
    Right = 2,
    Bottom = 3,
    CenterY = 4,
    Top = 5
};

struct BetterEditSettings {
    float customGridSize = 30.0f;
    bool snapToGrid = true;
    bool showLayerPreview = true;
    bool platformerSnapAssist = true;
    int32_t activeGroupFilter = 0;
    std::vector<int32_t> favoriteObjectIds{1, 8, 12, 1329, 1914};
};

class EditorTools {
public:
    static std::vector<EditorObjectState> massSelectByBox(
        const std::vector<EditorObjectState>& all,
        float minX, float minY, float maxX, float maxY
    );
    static std::vector<EditorObjectState> searchObjects(
        const std::vector<EditorObjectState>& all,
        int32_t objectIdFilter,
        int32_t groupFilter,
        int32_t layerFilter
    );
    static void moveGroup(std::vector<EditorObjectState>& selection, float dx, float dy);
    static void scaleGroup(std::vector<EditorObjectState>& selection, float factor, float anchorX, float anchorY);
    static void rotateGroup(std::vector<EditorObjectState>& selection, float degrees, float anchorX, float anchorY);
    static void alignSelection(std::vector<EditorObjectState>& selection, AlignMode mode);
    static void assignGroupId(std::vector<EditorObjectState>& selection, int32_t groupId, bool add);
};

} // namespace gder::better_edit
