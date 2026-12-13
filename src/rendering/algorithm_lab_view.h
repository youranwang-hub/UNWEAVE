#pragma once
#include "application/algorithm_lab.h"
#include "rendering/scene_viewport.h"
namespace unweave::view {
class AlgorithmLabView {
 AlgorithmLab lab_;CameraController camera_;Point3D camera_dimensions_;SceneViewport viewport_;SceneRenderer renderer_;int selected_=0,tab_=0,scroll_=0,body_step_=0,z_=0,page_=0;bool xray_=false;
 std::optional<DependencyGraph> graph_;std::string fingerprint_;std::vector<LevelDefinition> examples_;std::uint32_t seed_=300;bool force_search_=false;
public:
 explicit AlgorithmLabView(LevelDefinition level):lab_(level),camera_(level.dimensions),camera_dimensions_(level.dimensions){}
 void load(LevelDefinition level){if(lab_.busy())return;lab_.load(level);camera_=CameraController(level.dimensions);camera_dimensions_=level.dimensions;selected_=0;page_=0;fingerprint_.clear();}
 void load(const GameState& state){if(lab_.busy())return;lab_.load(state);camera_=CameraController(state.level().dimensions);camera_dimensions_=state.level().dimensions;selected_=0;page_=0;fingerprint_.clear();}
 void examples(std::vector<LevelDefinition> levels){examples_=std::move(levels);}
 bool draw(float dt,bool dark); // true: return to main menu
 void release(){viewport_.release();}
 AlgorithmLab& model(){return lab_;}
private:void refresh_graph();
};
}
