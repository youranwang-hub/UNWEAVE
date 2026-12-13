#pragma once
#include "application/sandbox_session.h"
#include "rendering/scene_viewport.h"
#include "rendering/ui_components.h"
#include "rendering/graph_layout.h"
#include <set>
#include <map>

namespace unweave::view {
class SandboxWorkspace {
    SandboxSession session_;
    CameraController camera_;
    SceneViewport viewport_;
    SceneRenderer renderer_;
    GenerationConfig config_;
    CompositeConfig special_;
    std::string seed_="105",message_;
    bool reset_confirmation_=false;bool solution_playback_=false;bool configuration_=true,advanced_=false,locked_dimensions_=true,xray_=false,confirm_=false,seed_focus_=false,details_=false;
    int pointer_owner_=0,graph_hover_=0;
    std::optional<DependencyEdge> selected_edge_;
    GraphLayout layout_;std::set<int> ready_nodes_;
    float timeline_target_=0;bool timeline_dragging_=false;
    int selected_=0,hover_=0,lab_tab_=0,detail_tab_=0,z_=0,body_step_=0;
    float split_=0.55f,scroll_=0,content_height_=0,appearance_=0,graph_zoom_=1,graph_age_=0;
    Vector2 graph_pan_{};Rectangle graph_area_{};
    std::size_t seen_epoch_=0;
    std::optional<DependencyGraph> graph_;
    std::string graph_key_;
    std::map<int,Vector2> graph_positions_;
    void sync_parameters();
    void configuration(float x,float& y,float w);
    void challenge(float x,float& y,float w);
    void timeline(float x,float& y,float w);
    void laboratory(float x,float& y,float w,float available);
    void graph(Rectangle area);
    void advanced_details(float x,float& y,float w);
    void report(float x,float& y,float w);
    bool start_generation();
public:
    explicit SandboxWorkspace(LevelRecord record);
    bool draw(float dt,bool dark,float speed=1);
    SandboxSession& model(){return session_;}
    const CameraController& camera()const{return camera_;}
    void open(){configuration_=true;session_.resume();appearance_=0;}
    void restore(const SavedSession& saved){session_.restore(saved);seen_epoch_=0;configuration_=false;sync_parameters();}
    void configure(bool value){configuration_=value;scroll_=0;}
    bool analyze(){configuration_=false;scroll_=0;return session_.enter_analysis();}
    void algorithm_mode(int tab);
    void play(){session_.start();configuration_=false;scroll_=0;}
    void release(){viewport_.release();}
};
}
