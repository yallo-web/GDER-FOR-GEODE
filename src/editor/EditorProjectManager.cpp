#include "gder/Types.hpp"
#include "gder/Utils.hpp"

#include <algorithm>

namespace gder::editor {

EditorProjectSave& upsertEditorProject(
    GderProfile& profile,
    int64_t projectId,
    std::string_view name,
    bool isPlatformer,
    uint32_t objectCount,
    float gridSize,
    int32_t activeLayer
) {
    for (auto& proj : profile.editorProjects) {
        if (proj.projectId == projectId) {
            if (!name.empty()) proj.projectName = std::string(name);
            proj.isPlatformer = isPlatformer;
            proj.objectCount = objectCount;
            proj.gridSize = gridSize;
            proj.activeLayer = activeLayer;
            proj.lastEditedEpoch = utils::currentEpochSeconds();
            return proj;
        }
    }
    EditorProjectSave created;
    created.projectId = projectId;
    created.projectName = std::string(name);
    created.isPlatformer = isPlatformer;
    created.objectCount = objectCount;
    created.gridSize = gridSize;
    created.activeLayer = activeLayer;
    created.lastEditedEpoch = utils::currentEpochSeconds();
    profile.editorProjects.push_back(std::move(created));
    return profile.editorProjects.back();
}

void toggleFavoriteEditorObject(EditorProjectSave& project, int32_t objectId) {
    auto it = std::find(project.favoriteObjectIds.begin(), project.favoriteObjectIds.end(), objectId);
    if (it != project.favoriteObjectIds.end()) {
        project.favoriteObjectIds.erase(it);
    } else {
        project.favoriteObjectIds.push_back(objectId);
    }
}

} // namespace gder::editor
