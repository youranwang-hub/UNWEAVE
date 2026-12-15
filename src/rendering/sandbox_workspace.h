#pragma once
#include "rendering/scene_click.h"
#include "application/sandbox_session.h"
#include "rendering/scene_viewport.h"
#include "rendering/ui_components.h"
#include "rendering/graph_layout.h"
#include <set>
#include "application/arrow_editor.h"
#include <map>
#include "rendering/workspace_layout.h"

namespace unweave::view {
class SandboxWorkspace {
    std::filesystem::path design_path_=std::filesystem::path(GetApplicationDirectory())/"saves"/"design.json";
    ArrowEditor editor_;
    GameController editor_preview_{editor_.preview()};
    std::optional<CameraController> saved_camera_;
    BackgroundJob editor_job_;
    std::optional<LevelRecord> edited_record_;
    bool editor_resize_=false,editor_clear_=false,editor_right_dragged_=false;
    Vector2 editor_right_press_{};
    std::optional<Point3D> editor_hover_;
    void editor_point(Point3D p){edit_x_=p.x;edit_z_=p.z;
        if(editor_.draft().size()>=2&&p==editor_.draft().back()){editor_.finish();editor_notice_="箭头已完成，点击空格开始下一支";refresh_editor();return;}
        bool ok=editor_.click(p);editor_notice_=ok?"":"只能沿高亮相邻格延伸";if(ok)refresh_editor();}

    void play_design(){editor_apply_=true;if(session_.started()&&!session_.challenge().complete())confirm_=true;else{session_.use_design(*edited_record_);editing_=false;configuration_=false;session_.start();editor_apply_=false;}}
    bool editing_=false,editor_apply_=false;
    Vector2 editor_press_{},challenge_press_{};
    int challenge_press_arrow_=0;
    SceneClick reverse_click_;
    LabDoubleClick lab_click_;
    int edit_x_=0,edit_y_=0,edit_z_=0,edit_size_=5;
    std::string editor_notice_;
    void edit_panel(float x,float& y,float w);
    void verify_editor(){LevelRecord r;r.level=editor_.level();editor_job_.start([r]{JobResult out;out.solve=Solver::solve(GameState(r.level));return out;});}

    void refresh_editor(){edited_record_.reset();editor_preview_=GameController(editor_.preview());}
    void open_editor(){session_.suspend();saved_camera_=camera_;camera_=CameraController(editor_.level().dimensions);selected_=hover_=0;editing_=true;edit_size_=editor_.level().dimensions.x;scroll_=0;}
    void close_editor(){editing_=false;editor_job_.cancel();if(saved_camera_)camera_=*saved_camera_;session_.resume();scroll_=0;}
    SandboxSession session_;
    CameraController camera_;
    SceneViewport viewport_;
    SceneRenderer renderer_;
    GenerationConfig config_;
    CompositeConfig special_;
    std::string seed_="105",message_;
    bool reset_confirmation_=false;bool solution_playback_=false;bool configuration_=true,advanced_=false,xray_=false,confirm_=false,seed_focus_=false,details_=false;
    std::size_t pick_index_=0;
    std::vector<int> pick_hits_;
    float notice_time_=0;
    void notify(std::string text){message_=std::move(text);notice_time_=4;}
    std::optional<DifficultyMetrics> metrics_;
    std::string metrics_key_;
    bool wheel_consumed_=false;
    int adjacency_offset_=0;
    void adjacency_list(float x,float& y,float w);
    int pointer_owner_=0,graph_hover_=0;
    std::optional<DependencyEdge> selected_edge_;
    GraphLayout layout_;std::set<int> ready_nodes_;
    float timeline_target_=0;bool timeline_dragging_=false;
    int selected_=0,hover_=0,lab_tab_=0,detail_tab_=0,z_=0,body_step_=0;
    WorkspaceLayout workspace_layout_;
    bool split_dragging_=false,split_armed_=false;
    int split_mode_=-1;
    float split_=0.55f,scroll_=0,content_height_=0,appearance_=0,graph_zoom_=1,graph_age_=0;
    Vector2 graph_pan_{};Rectangle graph_area_{};
    std::size_t seen_epoch_=0;
    std::optional<DependencyGraph> graph_;
    std::string graph_key_;
    std::map<int,Vector2> graph_positions_;
    void sync_parameters();
    void configuration(float x,float& y,float w);
    void challenge(float x,float& y,float w);
    bool challenge_more_=false;
    void challenge_actions(float x,float y,float w);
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
    void design_path(std::filesystem::path path){design_path_=std::move(path);}
    void lab_details_smoke(int tab){
        details_=true;detail_tab_=tab;scroll_=535;
    }
    bool editor_smoke(int frame){
        if(frame==1)open_editor();
        if(frame==10){editor_.clear();editor_point({0,0,0});editor_point({1,0,0});editor_point({1,0,0});verify_editor();}
        return edited_record_.has_value()&&replay_solution(GameState(edited_record_->level),edited_record_->reference)&&session_.challenge().snapshot().actions.empty();
    }
    void open(){challenge_more_=false;configuration_=!session_.started();session_.resume();appearance_=0;seed_focus_=false;message_.clear();}
    void restore(const SavedSession& saved){session_.restore(saved);seen_epoch_=0;configuration_=false;sync_parameters();}
    void configure(bool value,bool advanced){advanced_=advanced;configure(value);}
    void configure(bool value){configuration_=value;scroll_=0;if(!value)session_.resume();}
    bool analyze(){configuration_=false;scroll_=0;return session_.enter_analysis();}
    void algorithm_mode(int tab);
    void play(){session_.start();configuration_=false;scroll_=0;}
    void release(){viewport_.release();}
};
}
