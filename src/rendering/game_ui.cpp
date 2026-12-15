#include "rendering/prototype.h"
#include "rendering/challenge_ui.h"

#include "application/storage.h"

#include "application/quality.h"

#include "rendering/theme.h"
#include "rendering/audio.h"
#include "rendering/scene_viewport.h"
#include "rendering/algorithm_lab_view.h"
#include "rendering/sandbox_workspace.h"

#include "application/background_job.h"

#include "raymath.h"
#include "rlgl.h"

#include <array>

#include <filesystem>

#include <iostream>

#include <random>

#include <stdexcept>
#ifdef _WIN32
extern "C" __declspec(dllimport) void* __stdcall ImmAssociateContext(void*,void*);
#endif



namespace unweave::view {

namespace {

enum class Screen { Main, Chapters, Levels, Infinite, Settings, Playing, Paused, Complete, Loading, Lab, Overview, Sandbox, Help };

const char* chapters[]={"初见空间","交错迷宫","共生秩序","空间边界","组合挑战"};

const char* names[]={"宽度","高度","深度","填充率 (0.05–0.85)","最短长度","最长长度","转折概率","可反向数量","钥匙锁数量","共生对数","反向预算","随机种子"};

struct Parameters {

    std::array<std::string,12> fields{{"5","5","5","0.48","6","14","0.75","0","0","0","3","100"}};

    bool exits=false;

    void preset(int difficulty){

        fields[0]=fields[1]=fields[2]=std::to_string(3+difficulty);

        fields[3]=std::array<const char*,4>{"0.20","0.45","0.48","0.52"}[difficulty];

        fields[4]=difficulty==0?"2":"6";fields[5]=difficulty==0?"4":"14";fields[6]="0.75";fields[7]=difficulty==0?"0":"1";

        fields[8]=difficulty<2?"0":"1";fields[9]=difficulty<2?"0":"1";exits=difficulty>=2;

    }

    std::pair<GenerationConfig,CompositeConfig> parse()const{

        auto integer=[&](int i){std::size_t used=0;long long n=std::stoll(fields[i],&used);if(used!=fields[i].size()||n<0||n>10000000000LL)throw std::invalid_argument("请输入合法整数");return n;};

        auto real=[&](int i){std::size_t used=0;double n=std::stod(fields[i],&used);if(used!=fields[i].size()||!std::isfinite(n))throw std::invalid_argument("请输入合法小数");return n;};

        GenerationConfig c;for(int i=0;i<3;++i)if(integer(i)<2||integer(i)>8)throw std::invalid_argument("尺寸必须在2至8之间");

        c.dimensions={static_cast<int>(integer(0)),static_cast<int>(integer(1)),static_cast<int>(integer(2))};c.target_fill=real(3);c.min_length=static_cast<std::size_t>(integer(4));c.max_length=static_cast<std::size_t>(integer(5));c.turn_probability=real(6);c.max_attempts=5000;

        if(c.target_fill<0.05||c.target_fill>0.85||c.min_length<2||c.max_length<c.min_length||c.max_length>18||c.turn_probability<0||c.turn_probability>1)throw std::invalid_argument("填充率、长度或转折概率超出范围");

        if(integer(10)>10)throw std::invalid_argument("反向预算最多为10");

        CompositeConfig s;s.reverse_count=static_cast<std::size_t>(integer(7));s.lock_count=static_cast<std::size_t>(integer(8));s.symbiosis_pairs=static_cast<std::size_t>(integer(9));s.reverse_budget=static_cast<int>(integer(10));s.restricted_exits=exits;

        if(s.reverse_count>4||s.lock_count>8||s.symbiosis_pairs>4||s.reverse_budget>10||s.reverse_count>static_cast<std::size_t>(s.reverse_budget))throw std::invalid_argument("特殊机制数量或反向预算超出范围");

        if(integer(11)>4294967295LL)throw std::invalid_argument("种子必须为32位无符号整数");return {c,s};

    }

    std::uint32_t seed()const{return static_cast<std::uint32_t>(std::stoull(fields[11]));}

};

bool button(Rectangle r,const std::string& text,bool enabled=true,ui::Button style=ui::Button::Secondary){return ui::button(r,text,style,enabled);}

void volume_slider(Rectangle r,const char* label,float& value){
    const auto percent=std::to_string(int(value*100))+"%";
    ui::text(label,r.x,r.y,18);
    ui::text(percent,r.x+r.width-ui_measure(percent,18).x,r.y,18,theme.accent);
    ui::slider({r.x,r.y+24,r.width,30},value,0,1,std::string("volume:")+label);
}
void star(Vector2 center,float radius,Color color){for(int i=0;i<10;++i){float a=-PI/2+i*PI/5,b=a+PI/5;float r=i%2?radius*0.43f:radius,r1=i%2?radius:radius*0.43f;DrawTriangle(center,{center.x+std::cos(b)*r1,center.y+std::sin(b)*r1},{center.x+std::cos(a)*r,center.y+std::sin(a)*r},color);}}

LevelRecord generated_record(const GenerationResult& r){

    LevelRecord record;record.seed=r.seed;record.generator_version=r.generator_version;record.config=r.config;record.composite=r.composite_config;record.level=*r.level;

    record.level.rules.hint_budget=3;record.level.rules.undo_budget=5;record.reference=r.reference_actions;

    record.target_optimal=r.optimality_proven;record.reverse_target=r.minimum_reversals.value_or(static_cast<int>(std::count_if(record.reference.begin(),record.reference.end(),[](auto a){return a.kind==ActionKind::Reverse;})));

    return record;

}

}

int run_game(int argc,char** argv){

    if(argc>1 && std::string(argv[1])=="--prototype-smoke"){char option[]="--smoke";char* args[]={argv[0],option};return run_prototype(2,args);}

    if(argc>2 && std::string(argv[1])=="--export-showcases"){export_showcases(std::filesystem::u8path(argv[2]));return 0;}

    const bool shared_space_smoke=argc>1&&std::string(argv[1])=="--shared-space-smoke";
    const bool campaign_ui_smoke=argc>1&&std::string(argv[1])=="--campaign-ui-smoke";
    const bool editor_smoke=argc>1&&std::string(argv[1])=="--editor-smoke";
    const bool resize_smoke=argc>1&&std::string(argv[1])=="--scale-smoke";
    const bool lab_clarity_smoke=argc>1&&std::string(argv[1])=="--lab-clarity-smoke";
    const bool ux_smoke=lab_clarity_smoke||(argc>1&&std::string(argv[1])=="--ux-smoke");
    const bool v2_inspect=argc>1&&std::string(argv[1])=="--v2-inspect";
    const bool v2_smoke=resize_smoke||ux_smoke||(argc>1 && std::string(argv[1])=="--v2-smoke");
    const bool presentation_smoke=argc>1 && std::string(argv[1])=="--presentation-smoke";
    const bool unified_smoke=argc>1 && std::string(argv[1])=="--unified-smoke";
    const bool lab_smoke=argc>1 && std::string(argv[1])=="--lab-smoke";
    const bool smoke=shared_space_smoke||campaign_ui_smoke||editor_smoke||v2_smoke||unified_smoke||presentation_smoke||lab_smoke||(argc>1 && std::string(argv[1])=="--smoke");

    const auto executable=std::filesystem::path(GetApplicationDirectory());

    if(argc>2 && std::string(argv[1])=="--export-campaign"){export_campaign(std::filesystem::u8path(argv[2]));return 0;}

    SaveStore store(executable/((smoke||v2_inspect)?"smoke-saves":"saves"));

    std::string warning;auto progress=store.load_progress(warning);auto settings=store.load_settings(warning);

    std::vector<LevelRecord> campaign;

    try{campaign=load_campaign(executable/"data"/"levels");}catch(const std::exception& e){warning=std::string("主线数据不可用：")+e.what();}

    auto saved=store.load_session(warning);

    SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_WINDOW_RESIZABLE|(smoke?FLAG_WINDOW_HIDDEN:0));

    InitWindow(settings.width,settings.height,"UNWEAVE - Unweave Space");if(!IsWindowReady())return 1;

    #ifdef _WIN32
    ImmAssociateContext(GetWindowHandle(),nullptr);
#endif
    load_ui_font(executable);AudioDirector audio(executable/"data"/"audio"/"gymnopedie-no-1.mp3");ui_feedback=[&]{audio.play(Cue::Select);};

    SetWindowMinSize(1100,760);SetExitKey(KEY_NULL);SetTargetFPS(smoke?0:60);

    Screen screen=Screen::Main;int chapter=0,hover=0,inspected=0,focus=-1;bool xray=settings.xray,campaign_mode=false,awarded=false;

    std::vector<LevelRecord> showcases;for(int i=1;i<=3;++i){try{showcases.push_back(SaveStore::read_level(executable/"data"/"showcases"/(std::to_string(i)+".json")));}catch(...) {}}

    GameController preview(showcases.empty()?prototype_level():showcases.back().level);CameraController preview_camera(preview.state().level().dimensions);SceneViewport menu_view,game_view;AlgorithmLabView lab(preview.state().level());
    if(campaign.size()==25)lab.examples({preview.state().level(),campaign[10].level,campaign[20].level});

    SandboxWorkspace workspace(showcases.empty()?LevelRecord{0,0,105,"",GenerationConfig{}, {},preview.state().level()}:showcases.back());
    bool workspace_restored=false;std::size_t workspace_epoch=0,workspace_revision=0;
    const bool developer=v2_inspect||(argc>1&&std::string(argv[1])=="--developer");
    workspace.developer(developer);
    workspace.design_path(executable/((smoke||v2_inspect)?"smoke-saves":"saves")/"design.json");
    Parameters parameters;BackgroundJob job;GameController game;LevelRecord current;CameraController camera(game.state().level().dimensions);SceneRenderer renderer;

    std::size_t cycle=0;Vector2 last_mouse{};std::string notice=warning;int frame=0;int lab_phase=0;bool smoke_ok=true;float shown_progress=0,complete_age=0;bool presentation_cleared=false;bool lab_return_play=false;int shared_stage=0,shared_wait=0;bool reopened_challenge=false,reopened_lab=false;

    std::string hint_message;
    SceneClick reverse_click;
    SpatialDrawer campaign_drawer;
    auto begin=[&](LevelRecord record,bool mainline){campaign_drawer={};job.cancel();hover=inspected=0;current=std::move(record);campaign_mode=mainline;game=GameController(current.level);game.targets(current.reverse_target,current.mistake_target);camera=CameraController(current.level.dimensions);reverse_click.cancel();hint_message.clear();awarded=false;notice.clear();shown_progress=0;complete_age=0;screen=Screen::Playing;};

    auto save=[&](){try{store.save_session(current,game,campaign_mode);saved=store.load_session(warning);}catch(const std::exception& e){notice=e.what();}};

    auto back=[&](){job.cancel();if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete){save();game.pause(true);}screen=Screen::Main;focus=-1;notice.clear();};

    display::Canvas ui_canvas;
    while(!WindowShouldClose()){
        ui_canvas.prepare();

        audio.update(settings.music_volume,settings.sound_volume);
        const float dt=smoke?1.0f/60:std::min(GetFrameTime(),0.1f);

        if(auto result=job.poll()){

            if(!result->error.empty()){notice=result->error;screen=Screen::Infinite;}

            else if(result->generation){

                if(result->generation->status==GenerationStatus::Success){begin(generated_record(*result->generation),false);save();game.pause(true);screen=Screen::Overview;}

                else{notice=result->generation->status==GenerationStatus::InvalidConfig?"生成参数无效，请调整参数。":result->generation->status==GenerationStatus::AttemptLimit?"达到候选尝试上限，请更换种子或调整参数。":"候选未通过质量或可解性验证，请更换种子或调整参数。";screen=Screen::Infinite;}

            }else if(result->solve){game.accept_hint(std::move(*result->solve),result->revision);hint_message=game.message();if(game.hint_arrow())inspected=game.hint_arrow();save();}

        }

        bool escape=false;int key=0;

        while(screen!=Screen::Sandbox&&screen!=Screen::Lab&&(key=GetKeyPressed())!=0){

            if(key==KEY_ESCAPE)escape=true;

            if(screen==Screen::Playing){

                if(key==KEY_X)xray=!xray;if(key==KEY_F)camera.reset();

                if(key==KEY_TAB&&xray&&!ui::keyboard_focus)++cycle;

                if(key==KEY_Z&&(IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL))&&!job.running()&&game.can_undo()){game.undo();save();}

                if(key==KEY_H&&!job.running()&&!game.busy()&&game.state().hint_remaining()>0){auto state=game.state();auto rev=game.revision();job.start([state,rev]{JobResult r;r.solve=Solver::solve(state);r.revision=rev;return r;});}

            }

            if(screen==Screen::Infinite&&focus>=0&&key==KEY_BACKSPACE&&!parameters.fields[focus].empty())parameters.fields[focus].pop_back();

        }

        for(int c=GetCharPressed();c!=0;c=GetCharPressed())if(screen==Screen::Infinite&&focus>=0&&((c>='0'&&c<='9')||c=='.')&&parameters.fields[focus].size()<12)parameters.fields[focus]+=static_cast<char>(c);

        if(escape){if(screen==Screen::Playing){game.pause(true);screen=Screen::Paused;save();}else if(screen==Screen::Paused){game.pause(false);screen=Screen::Playing;}else back();}

        if(screen!=Screen::Playing)reverse_click.cancel();
        const float split=campaign_drawer.update(float(display::width()),float(display::height()),
            display::width()*.65f,dt,screen==Screen::Playing);
        const Rectangle scene_card{14,90,split-24,display::height()-104.f};
        const Rectangle playing_area{19,176,scene_card.width-10,display::height()-274.f};
        auto play_camera=[&]{
            auto c=camera.camera();
            const float aspect=playing_area.width/playing_area.height;
            if(aspect<1)c.fovy=2*std::atan(std::tan(c.fovy*DEG2RAD/2)/aspect)*RAD2DEG;
            return c;
        };
        const Rectangle sidebar{split+10,90,display::width()-split-24,scene_card.height};
        const Rectangle dock{split-248,display::height()-80.f,212,56};
        if(screen==Screen::Playing){

            const auto scene_mouse=display::mouse();const bool scene_input=!campaign_drawer.captured&&CheckCollisionPointRec(scene_mouse,playing_area);

            camera.update(scene_input);const auto mouse=display::mouse();if(Vector2Distance(mouse,last_mouse)>2)cycle=0;last_mouse=mouse;

            const auto hits=MousePicker::hits(SceneViewport::ray(mouse,play_camera(),playing_area),game.state());hover=hits.empty()||!scene_input?0:hits[xray?cycle%hits.size():0];

            if(campaign_drawer.open()){
                if(int id=campaign_drawer.scene_click(scene_input,hover,inspected,!job.running()&&!game.busy())){
                    audio.play(Cue::Select);
                    if(game.request_extract(id))save();
                }
            }else if(scene_input&&hover&&!job.running()&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)&&!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)){

                audio.play(Cue::Select);if(game.request_extract(hover))save();

            }

            int reverse_arrow=reverse_click.update(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT),IsMouseButtonDown(MOUSE_BUTTON_RIGHT),IsMouseButtonReleased(MOUSE_BUTTON_RIGHT),scene_input&&IsWindowFocused()&&!game.busy()&&!job.running(),mouse,hover,IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsMouseButtonDown(MOUSE_BUTTON_MIDDLE));
            if(reverse_arrow){inspected=reverse_arrow;if(game.can_reverse(reverse_arrow)){audio.play(Cue::Select);if(game.reverse(reverse_arrow))save();}else notice="当前箭头不可反向或次数已用完";}
            const auto revision=game.revision();game.update(dt,settings.animation_speed);

            if(revision!=game.revision())save();

            if(game.complete()){

                if(!awarded){if(campaign_mode&&progress.unlocked(current.number-1)){progress.record(current.number-1,game.stars());try{store.save_progress(progress);}catch(const std::exception& e){notice=e.what();}}awarded=true;save();}

                screen=Screen::Complete;

            }

        }

        if(smoke&&!shared_space_smoke&&!campaign_ui_smoke&&!v2_smoke&&!unified_smoke&&!lab_smoke&&!presentation_smoke){

            if(frame==1){smoke_ok&=campaign.size()==25;if(!campaign.empty())begin(campaign[0],true);}

            if(frame>3 && frame%90==0 && !game.complete()&&!game.busy()){

                const auto solved=Solver::solve(game.state());smoke_ok&=solved.status==SolveStatus::SOLVED;

                if(!solved.actions.empty()){const auto a=solved.actions.front();if(a.kind==ActionKind::Reverse)game.reverse(a.arrow_id);else game.request_extract(a.arrow_id);}

            }

            if(frame>10 && frame<100){camera.orbit({9,0.5f});if(frame==30)camera.pan({20,10});if(frame==50)camera.zoom(1);}
            if(frame==100){camera.reset();settings.dark=true;}
            if(frame==160)settings.dark=false;
            if(frame==2){game.pause(true);screen=Screen::Paused;save();}

            if(frame==3){game.pause(false);screen=Screen::Playing;}

            if(frame==1400){smoke_ok&=game.complete()&&progress.stars[0]>0;std::string w;auto restored=store.load_session(w);smoke_ok&=restored.has_value();std::cout<<"game_system_smoke passed="<<smoke_ok<<" campaign="<<campaign.size()<<" cleared="<<game.complete()<<'\n';break;}

        }

        if(shared_space_smoke){
            if(frame==1){workspace.model().use_design(campaign.at(4));screen=Screen::Sandbox;settings.dark=false;SetWindowSize(1280,800);}
            if(frame==2)workspace.play();
            if(frame>3&&(shared_stage==0||shared_stage==2)){
                auto& g=shared_stage==0?workspace.model().challenge():workspace.model().lab().game();
                auto target=shared_stage==0?2u:5u;
                if(!g.busy()){
                    if(g.snapshot().actions.size()<target){auto solve=Solver::solve(g.state());smoke_ok&=solve.status==SolveStatus::SOLVED&&!solve.actions.empty();if(!solve.actions.empty()){auto a=solve.actions.front();smoke_ok&=a.kind==ActionKind::Extract;g.pause(false);g.request_extract(a.arrow_id);}}
                    else ++shared_stage;
                }
            }
            // Reopen mid-animation and verify that the challenge resumes.
            bool& reopened=workspace.model().analyzing()?reopened_lab:reopened_challenge;
            if(!reopened&&workspace.model().challenge().busy()){
                reopened=true;
                workspace.model().suspend();
                workspace.open();
                smoke_ok&=!workspace.model().challenge().paused();
            }
            if(shared_stage==4&&++shared_wait>45){smoke_ok&=reopened_challenge&&reopened_lab;shared_stage=5;}
            if(frame>2500){smoke_ok=false;break;}
        }
        if(campaign_ui_smoke){
            if(frame==1){SetWindowSize(1280,800);settings.dark=false;begin(campaign.at(18),true);}
            if(frame==70){settings.dark=true;SetWindowSize(1100,760);}
            if(frame==140){settings.dark=false;SetWindowSize(1600,900);}
            if(frame==210){settings.dark=true;SetWindowSize(1920,1080);}
            if(frame==260){screen=Screen::Chapters;settings.dark=false;SetWindowSize(1280,800);}
            if(frame==290){screen=Screen::Levels;settings.dark=true;chapter=0;}
            if(frame==316){screen=Screen::Settings;settings.dark=false;}
            if(frame==350){screen=Screen::Paused;game.pause(true);settings.dark=false;SetWindowSize(1600,900);}
            if(frame==72||frame==139||frame==145||frame==209)campaign_drawer.toggle();
            if(campaign_drawer.open()){inspected=13;hover=0;}else hover=5;
        }
        if(presentation_smoke){
            if(frame==1){screen=Screen::Settings;settings.dark=false;settings.music_volume=0.1f;settings.sound_volume=0;SaveStore store_test(executable/"smoke-saves"/"audio");store_test.save_settings(settings);std::string w;auto s=store_test.load_settings(w);smoke_ok&=s.sound_volume==0&&s.music_volume==0.1f;}
            if(frame==35){settings.dark=true;settings.music_volume=0;settings.sound_volume=0.2f;}
            if(frame>=40&&frame<=90&&frame%10==0)audio.play(Cue((frame/10-4)%int(Cue::Count)));
            if(frame==90){screen=Screen::Chapters;SetWindowSize(1100,760);}
            if(frame==100){screen=Screen::Levels;chapter=3;SetWindowSize(1600,900);}
            if(frame==110){SetWindowSize(1280,800);begin(campaign.at(20),false);}
            if(frame>110&&frame<850&&frame%60==0&&!game.complete()&&!game.busy()){
                auto solved=Solver::solve(game.state());smoke_ok&=solved.status==SolveStatus::SOLVED;if(!solved.actions.empty()){auto a=solved.actions.front();if(a.kind==ActionKind::Reverse)game.reverse(a.arrow_id);else game.request_extract(a.arrow_id);}
            }
            if(game.complete()&&frame>110)presentation_cleared=true;
            if(frame==850)screen=Screen::Infinite;
            if(frame==900){screen=Screen::Main;settings.dark=false;}
            if(frame==1000){smoke_ok&=presentation_cleared&&audio.ready()&&audio.resources_valid()&&audio.music_seconds()>180&&audio.blocks()>0&&audio.played()>=6;std::cout<<"presentation_smoke passed="<<smoke_ok<<" audio_ready="<<audio.ready()<<" audio_resources="<<audio.resources_valid()<<" music_updates="<<audio.blocks()<<" cues="<<audio.played()<<" completed="<<presentation_cleared<<'\n';break;}
        }

        if(unified_smoke){
            if(frame==1){begin(showcases.at(0),false);game.pause(true);screen=Screen::Overview;}
            if(frame==8){lab.load(game.state());lab_return_play=false;lab.model().analyze();screen=Screen::Lab;}
            if(frame>8&&!lab.model().busy()&&lab.model().analysis()){
                if(!lab.model().game().complete()){if(!lab.model().game().busy())lab.model().step_solution();}
                else if(lab_phase==0){screen=Screen::Overview;lab_phase=1;}
                else if(lab_phase++>10){smoke_ok=game.snapshot().actions.empty();std::cout<<"unified_lab_smoke passed="<<smoke_ok<<" overview_analysis_replay_return=1\n";break;}
            }
            if(frame>4000){smoke_ok=false;break;}
        }
        if(lab_smoke){
            if(frame==1)SetWindowSize(1100,760);
            if(frame==2)SetWindowSize(1600,900);
            if(frame==3)SetWindowSize(1280,800);
            if(frame==5){lab.load(campaign.at(10).level);lab.model().analyze(true);screen=Screen::Lab;}
            if(frame==70)settings.dark=true;if(frame==140)settings.dark=false;
            auto& model=lab.model();
            if(frame>5&&!model.busy()&&model.analysis()){
                if(lab_phase==0){if(model.cursor()<20)model.step_event();else{model.reset();model.play_solution();lab_phase=1;}}
                else if(lab_phase==1&&model.game().complete()){model.generate(301);lab_phase=2;}
                else if(lab_phase==2&&model.analysis()->generation){model.play_events();lab_phase=3;}
                else if(lab_phase==3&&!model.playing()&&model.cursor()==model.analysis()->trace.events.size()){model.reset();model.play_solution();lab_phase=4;}
                else if(lab_phase==4&&model.game().complete()){std::cout<<"lab_graphics_smoke passed=1 search_and_generation_cleared=2 frame="<<frame<<'\n';break;}
            }
            if(frame>4000){smoke_ok=false;std::cout<<"lab_graphics_smoke passed=0 phase="<<lab_phase<<'\n';break;}
        }

        if(screen==Screen::Playing||screen==Screen::Complete)audio.observe(game);else if(screen==Screen::Lab){if(lab.model().action_cursor()>0)audio.observe(lab.model().game());}
        if(screen==Screen::Complete)complete_age+=dt;
        theme=make_theme(settings.dark);const Color background=theme.background;const Color ink=theme.ink;

        theme=make_theme(settings.dark);ui::frame(dt);BeginDrawing();ui_canvas.begin();ClearBackground(background);

        const int width=display::width(),height=display::height();

        if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete){
            ui::glass_surface(scene_card,theme.panel,22,false);
            if(hover&&!campaign_drawer.open())inspected=hover;
            if(inspected&&game.state().arrow(inspected).removed)inspected=0;
            const int highlight=hover?hover:campaign_drawer.hover()?campaign_drawer.hover():inspected;
            game_view.draw(renderer,game,play_camera(),playing_area,highlight,xray,settings.dark,false,{},display::width()-400,
                !campaign_drawer.open()||!highlight||highlight==game.hint_arrow());
        }

        auto sculpture=[&](Rectangle r){
            ui::box(r,SceneViewport::stage(settings.dark),28);
            preview_camera.orbit({dt*(ui::over(r)?13:7),0});
            menu_view.draw(renderer,preview,preview_camera.camera(),{r.x+12,r.y+12,r.width-24,r.height-24},0,false,settings.dark,true);
        };
        if(screen!=Screen::Sandbox&&screen!=Screen::Main&&screen!=Screen::Playing){DrawRectangle(0,0,width,screen==Screen::Paused||screen==Screen::Complete?86:135,background);DrawText("UNWEAVE",30,22,30,ink);DrawText("解构空间",235,32,17,ink);}

        auto control=[&](float x,float y,float w,const std::string& label,bool enabled=true,ui::Button style=ui::Button::Secondary){return button({x,y,w,style==ui::Button::Primary?48.0f:44.0f},label,enabled,style);};

        if(screen==Screen::Main){
            ui::GlassScope glass;
            float w=std::min(width*.43f,655.f),right=w+54,span=width-right-36;
            float tile=(height-154)*.192f,top=height-36-2*tile-16;
            ui::cube({55,51},19,theme.accent);
            ui::text("解构空间",88,34,21);
            if(ui::button({float(width-235),30,90,42},"玩法",ui::Button::Ghost))screen=Screen::Help;
            if(ui::button({float(width-133),30,90,42},"设置",ui::Button::Ghost))screen=Screen::Settings;
            ui::box({36,104,w,top-120},theme.panel,24);
            float mid=(104+top-16)/2;
            ui::text("THE ART OF UNRAVELING",68,mid-96,13,theme.accent);
            int size=100;
            while(size>60&&ui_measure("UNWEAVE.",size).x>w-65)--size;
            ui::text("UNWEAVE",65,mid-62,size);
            ui::text(".",65+ui_measure("UNWEAVE",size).x,mid-62,size,theme.accent);
            ui::text("在交错之中，寻找秩序。",68,mid+60,21);
            sculpture({right,104,span,top+tile-104});
            int stars=0,cleared=0;
            for(int value:progress.stars){stars+=value;cleared+=value>0;}
            float half=(span-16)/2,base=height-36-tile;
            for(int i=0;i<2;++i){
                float x=right+i*(half+16),cy=base+tile/2;
                ui::box({x,base,half,tile},ui::tile_color(i?2:1),19);
                ui::text(i?"星级":"主线进度",x+24,cy-39,15);
                ui::text(std::to_string(i?stars:cleared)+(i?" / 75":" / 25"),x+24,cy-9,26);
                if(i)star({x+half-50,cy},25,theme.ink);
                else ui::cube({x+half-50,cy},22,theme.ink);
            }
            if(ui::entry({36,top,w,tile},"home-campaign","主线闯关","CAMPAIGN",true,campaign.size()==25))screen=Screen::Chapters;
            if(ui::entry({36,top+tile+16,w,tile},"home-sandbox","自由解构","SANDBOX",false)){
                if(!workspace_restored&&saved&&!saved->campaign){workspace.restore(*saved);workspace_restored=true;}
                workspace.open();workspace_restored=true;screen=Screen::Sandbox;
            }

        }else if(screen==Screen::Sandbox){
            bool home=workspace.draw(dt,settings.dark,settings.animation_speed);
            auto& model=workspace.model();
            if(model.started()&&(home||workspace_epoch!=model.epoch()||workspace_revision!=model.challenge().revision())){
                try{store.save_session(model.record(),model.challenge(),false);saved=store.load_session(warning);}catch(const std::exception& e){warning=e.what();}
                workspace_epoch=model.epoch();workspace_revision=model.challenge().revision();
            }
            if(model.analyzing()){if(model.lab().action_cursor())audio.observe(model.lab().game());}else audio.observe(model.challenge());
            if(home)screen=Screen::Main;
        }else if(screen==Screen::Help){
            ui::box({48,135,width-96.f,420},theme.panel,24);
            ui::text("在交错之中，寻找秩序",80,165,36);
            ui::text("观察空间，选择箭头，沿头部方向完整抽离。",80,235,22);
            ui::label("右键拖动旋转 · 中键平移 · 滚轮缩放",80,290);
            ui::label("左键单击抽离 · 右键单击反向。",80,330);
            ui::label("反向交换头尾；钥匙解除锁定；共生组同步抽离；限制出口需观察边界。",80,370);
            ui::label("点击右侧图标查看空间解析。单击选中箭头，双击抽离。",80,410);
            if(ui::button({80,490,240,44},"返回首页",ui::Button::Primary))screen=Screen::Main;
        }else if(screen==Screen::Lab){
            if(lab.draw(dt,settings.dark)){screen=lab_return_play?Screen::Playing:Screen::Overview;game.pause(!lab_return_play);notice.clear();}
        }else if(screen==Screen::Chapters||screen==Screen::Levels){
            ui::GlassScope glass;
            bool levels=screen==Screen::Levels;
            float span=width*.51f,cw=(span-16)/2,ch=(height-278)/3.f;
            sculpture({span+54,106,width-span-90,height-144.f});
            ui::text(levels?chapters[chapter]:"章节选择",36,108,30);
            if(ui::button({span-114,110,150,44},levels?"章节选择":"返回首页",ui::Button::Ghost))
                screen=levels?Screen::Chapters:Screen::Main;
            for(int i=0;i<5;++i){
                int index=levels?chapter*5+i:i*5;
                bool open=progress.unlocked(index);
                float x=36+(i%2)*(cw+16),y=186+(i/2)*(ch+16);
                Rectangle r{x,y,cw,ch};
                std::string key=(levels?"level":"chapter")+std::to_string(index);
                bool hit=ui::button(r,"",ui::Button::Ghost,open,key);
                float hover=ui::ease(key+":tile",open&&ui::over(r)?1.f:0.f);
                Color fill=open?ui::tile_color(i):theme.disabled;
                ui::box(r,ui::mix(fill,theme.accent,hover*(ui::active_control==key?.36f:.16f)),18);
                if(open)ui::focus_ring(key,r);
                Color c=open?ink:theme.muted;
                int number=levels?index+1:i+1;
                ui::text(std::string(levels?"LEVEL  ":"CHAPTER  ")+(number<10?"0":"")+std::to_string(number),x+22,y+17,13,c);
                ui::text(levels?"关卡 "+std::to_string(number):std::string(chapters[i]),x+22,y+ch*.36f,24,c);
                if(!open){
                    Vector2 p{x+cw-35,y+32};
                    DrawRing({p.x,p.y-2},5,7,180,360,24,c);
                    ui::box({p.x-9,p.y-3,18,13},c,3);
                }else ui::draw_icon(ui::Icon::Next,{x+cw-35+hover*4,y+32},c,20);
                if(levels){
                    for(int j=0;j<3;++j)star({x+34+j*32,y+ch-29},13,j<progress.stars[index]?theme.accent:ui::mix(fill,theme.muted,.4f));
                }else for(int j=0;j<5;++j){
                    float step=(cw-40)/5;
                    ui::box({x+22+j*step,y+ch-31,step-5,8},progress.stars[index+j]?theme.accent:ui::mix(fill,theme.muted,.32f),4);
                }
                if(hit){
                    if(levels){begin(campaign[index],true);save();}
                    else{chapter=i;screen=Screen::Levels;}
                }
            }
            float x=52+cw,y=218+2*ch;
            if(!levels&&saved&&saved->campaign){
                if(ui::action_button({x,y,cw,ch},ui::Icon::Play,"继续主线挑战")){
                    campaign_drawer={};hover=inspected=0;shown_progress=0;hint_message.clear();
                    current=saved->record;campaign_mode=true;game=GameController::restore(saved->snapshot);
                    game.pause(false);camera=CameraController(current.level.dimensions);awarded=game.complete();screen=Screen::Playing;
                }
            }else{
                int sum=0;
                for(int i=0;i<(levels?5:25);++i)sum+=progress.stars[(levels?chapter*5:0)+i];
                ui::box({x,y,cw,ch},theme.panel,18);
                star({x+43,y+ch/2},21,theme.accent);
                ui::text(std::to_string(sum)+(levels?" / 15":" / 75"),x+86,y+ch/2-20,26);
            }
        }else if(screen==Screen::Overview){
            DrawText("解构实验室 · 空间概览",50,135,28,ink);
            const auto d=current.level.dimensions;
            DrawText(("种子 "+std::to_string(current.seed)+" · 尺寸 "+std::to_string(d.x)+" × "+std::to_string(d.y)+" × "+std::to_string(d.z)+" · 箭头 "+std::to_string(current.level.arrows.size())).c_str(),50,182,20,ink);
            camera.orbit({dt*6,0});game_view.draw(renderer,game,camera.camera(),{440,230,float(width-470),float(height-280)},0,xray,settings.dark,true);
            if(control(50,250,350,"自由挑战 / 继续挑战")){game.pause(false);screen=Screen::Playing;}
            if(developer&&control(50,315,350,"算法分析与解构报告",!lab.model().busy())){lab.load(game.state());lab_return_play=false;screen=Screen::Lab;}
            if(control(50,380,350,"创造下一个空间"))screen=Screen::Infinite;
            if(control(50,445,350,"返回主菜单"))back();
        }else if(screen==Screen::Infinite){

            DrawText("解构实验室 · 空间创造",50,95,24,ink);
            const char* difficulties[]={"入门","普通","困难","专家"};

            for(int i=0;i<4;++i)if(control(50.0f+i*210,145,195,difficulties[i]))parameters.preset(i);

            for(int i=0;i<12;++i){float x=50.0f+(i%3)*330,y=220.0f+(i/3)*90;

                DrawText(names[i],static_cast<int>(x),static_cast<int>(y)-23,18,ink);Rectangle box{x,y,290,42};DrawRectangleRounded(box,theme.roundness,8,focus==i?theme.hover:theme.panel);DrawText(parameters.fields[i].c_str(),static_cast<int>(x)+12,static_cast<int>(y)+10,20,theme.ink);

                if(CheckCollisionPointRec(display::mouse(),box)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))focus=i;

            }

            if(control(50,600,235,parameters.exits?"限制出口：开":"限制出口：关"))parameters.exits=!parameters.exits;

            if(control(300,600,180,"随机种子"))parameters.fields[11]=std::to_string(std::random_device{}());

            if(control(495,600,180,"复制种子"))SetClipboardText(parameters.fields[11].c_str());

            if(control(690,600,300,"生成并验证关卡",!job.running())){try{

                const auto parsed=parameters.parse();const auto seed=parameters.seed();

                if(job.start([parsed,seed]{JobResult r;const auto& s=parsed.second;bool special=s.reverse_count||s.lock_count||s.symbiosis_pairs||s.restricted_exits;r.generation=generate_quality(parsed.first,seed,s);return r;}))screen=Screen::Loading;

            }catch(const std::exception& e){notice=e.what();}}

            if(control(50,660,200,"返回"))back();


            for(int i=0;i<static_cast<int>(showcases.size());++i)if(control(300+i*120.0f,660,110,"习作 "+std::to_string(i+1))){begin(showcases[i],false);save();game.pause(true);screen=Screen::Overview;}


        }else if(screen==Screen::Loading){

            DrawText("正在生成并验证可解结构…",80,200,24,ink);

            if(control(80,270,260,"取消 / 返回")){job.cancel();screen=Screen::Infinite;notice="已取消，后台结果将被丢弃。";}

        }else if(screen==Screen::Settings){
            ui::GlassScope glass;
            const float left=(width-1160)*.5f,top=(height-580)*.5f+30;
            const float x=left+28,rx=left+522,sw=610;
            ui::glass_surface({left,top,470,580},theme.panel,22);
            ui::glass_surface({rx-28,top,666,580},theme.panel,22);
            ui::text("外观与交互",x,top+28,24);
            ui::text("声音",rx,top+28,24);
            ui::text("深色主题",x,top+98,18);ui::toggle({x+366,top+98,48,28},settings.dark);
            ui::text("默认空间透视",x,top+158,18);
            if(ui::toggle({x+366,top+158,48,28},settings.xray))xray=settings.xray;
            const auto speed=std::to_string(settings.animation_speed).substr(0,3)+"×";
            ui::text("动画速度",x,top+230,18);
            ui::text(speed,x+414-ui_measure(speed,18).x,top+230,18,theme.accent);
            ui::slider({x,top+266,414,30},settings.animation_speed,.5f,2.0f,"settings-animation-speed");
            ui::text("窗口尺寸",x,top+344,18);
            ui::box({x,top+384,414,52},theme.background,14);
            if(ui::segment({x+4,top+388,201,44},"1280 × 800",settings.width==1280)){settings.width=1280;settings.height=800;SetWindowSize(settings.width,settings.height);}
            if(ui::segment({x+209,top+388,201,44},"1600 × 900",settings.width==1600)){settings.width=1600;settings.height=900;SetWindowSize(settings.width,settings.height);}
            if(ui::button({x,top+502,414,50},"保存设置并返回",ui::Button::Primary)){try{store.save_settings(settings);screen=Screen::Main;}catch(const std::exception& e){notice=e.what();}}

            volume_slider({rx,top+98,sw,50},"背景音乐",settings.music_volume);
            volume_slider({rx,top+203,sw,50},"操作音效",settings.sound_volume);
            ui::label("两个音量独立保存；拖动滑块可实时试听。",rx,top+306);
            if(ui::action_button({rx+sw-152,top+292,152,46},ui::Icon::Play,"试听音效"))audio.play(Cue::Unlock);
            ui::glass_surface({rx,top+384,sw,168},ui::mix(theme.panel,theme.hover,.58f),17,false);
            ui::text(!audio.ready()?"音频设备不可用，当前静音":audio.piano_loaded()?"钢琴背景音乐 · 柔和提示音":"背景音乐加载失败；提示音仍可使用",rx+22,top+404,16,theme.accent);
            DrawLineEx({rx+22,top+445},{rx+sw-22,top+445},1,theme.border);
            ui::text("Gymnopedie No. 1 · Kevin MacLeod",rx+22,top+464,17);
            ui::label("incompetech.com · CC BY 4.0",rx+22,top+498);
            if(ui::button({rx+sw-194,top+474,172,44},"音乐来源与授权"))
                OpenURL("https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100787");

        }else if(screen==Screen::Playing){
            ui::pointer_captured=campaign_drawer.captured;
            ui::GlassScope glass;
            DrawRectangle(0,0,width,75,theme.panel);
            DrawLineEx({0,75},{float(width),75},1,theme.border);
            ui::text("UNWEAVE",30,18,20);
            ui::text("解构空间",31,47,12,theme.muted);
            if(ui::button({width-150.f,15,132,44},"暂停游戏")){game.pause(true);screen=Screen::Paused;save();}
            const auto& state=game.state();
            const auto d=state.level().dimensions;
            const auto dims=std::to_string(d.x)+" × "+std::to_string(d.y)+" × "+std::to_string(d.z);
            const float tag=ui_measure(dims,14).x+28;
            ui::text(campaign_mode?std::string(chapters[current.chapter])+" · 关卡 "+std::to_string(current.number):"解构实验室",30,99,26);
            ui::glass_surface({split-40-tag,102,tag,32},theme.hover,16,false);
            ui::text(dims,split-26-tag,108,14,theme.accent);
            ui::text("SPACE  "+std::to_string(current.seed),30,144,14,theme.accent);

            ui::glass_surface(dock,ui::mix(theme.panel,theme.hover,.52f),28);
            auto tool=[&](int i){return Rectangle{dock.x+8+52*i,dock.y+8,40,40};};
            if(ui::dock_icon(tool(0),ui::Icon::Camera,"恢复默认视角"))camera.reset();
            if(ui::dock_icon(tool(1),ui::Icon::Xray,"空间透视",true,"campaign-xray",xray))xray=!xray;
            if(ui::dock_icon(tool(2),ui::Icon::Copy,"复制关卡种子"))SetClipboardText(std::to_string(current.seed).c_str());
            ui::dock_icon(tool(3),ui::Icon::Help,campaign_drawer.open()?"单击选中 · 双击抽离 · 右键反向":"左键抽离 · 右键单击反向 · 右键拖动旋转 · 中键平移 · 滚轮缩放");

            ui::glass_surface(sidebar,ui::mix(theme.panel,theme.hover,.18f),22,false);
            const float x=sidebar.x+14,w=sidebar.width-28;
            const bool showing_graph=campaign_drawer.open();
            if(showing_graph){
                campaign_drawer.panel({x,105,w,height-232.f},state,inspected,hover,false);
            }
            const int id=!campaign_drawer.open()&&game.hint_arrow()?game.hint_arrow():inspected;
            if(!showing_graph){
                float y=104;
                const auto removed=std::count_if(state.arrows().begin(),state.arrows().end(),[](auto a){return a.removed;});
                const float target=float(removed)/std::max(std::size_t(1),state.arrows().size());
                shown_progress+=(target-shown_progress)*(1-std::exp(-10*dt));
                ui::progress_card(x,y,w,removed,state.arrows().size(),shown_progress);
                ui::glass_surface({x,y,w,136},theme.panel,16,false);
                if(id){
                    const auto& defs=state.level().arrows;
                    const auto& a=*std::find_if(defs.begin(),defs.end(),[&](const auto& arrow){return arrow.id==id;});
                    DrawCircleV({x+23,y+25},7,VisualStyle::identity(id));
                    ui::text("箭头 "+std::to_string(id),x+39,y+12,18);
                    const auto group=a.symbiosis_group?"共生组 "+std::to_string(*a.symbiosis_group):"独立箭头";
                    ui::label(std::string(a.reversible?"允许反向":"固定方向")+" · "+group,x+16,y+45);
                    std::string keys=a.key_ids.empty()?"无钥匙约束":"钥匙：";
                    for(int key:a.key_ids)keys+=std::to_string(key)+" ";
                    ui::label(ui::ellipsis(keys,w-32,14),x+16,y+72);
                    if(ui_measure(keys,14).x>w-32)ui::tooltip({x+16,y+72,w-32,21},"campaign-keys",keys);
                    auto motion=MovementEngine::simulate(state,id);
                    auto message=motion.success?std::string("可完整抽离"):motion.blocking_arrow?"被箭头 "+std::to_string(*motion.blocking_arrow)+" 阻挡":"当前运动约束阻挡";
                    ui::text(message,x+16,y+101,14,theme.accent);
                }else{
                    ui::text("选择箭头",x+18,y+26,18);
                    ui::label("悬停箭头查看属性",x+18,y+63);
                    ui::label("左键抽离 · 右键单击反向",x+18,y+90);
                }
                y+=156;
                ui::action_history(x,y,w,game.actions());
            }
            const float by=height-76.f,cell=(w-96)/3;
            if(hint_message!=game.message())hint_message.clear();
            if(job.running()||!hint_message.empty()){
                const auto msg=ui::ellipsis(job.running()?"正在后台求解…":hint_message,w-16,15);
                ui::box({x,by-40,w,32},theme.hover,10);
                ui::text(msg,x+(w-ui_measure(msg,15).x)/2,by-35,15,theme.accent);
            }
            if(developer&&!campaign_mode&&ui::button({x,by-98,w,42},"分析当前剩余空间",ui::Button::Secondary,!game.busy()&&!job.running()&&!lab.model().busy())){game.pause(true);lab.load(state);lab_return_play=true;screen=Screen::Lab;}
            auto slot=[&](int i){return Rectangle{x+i*(cell+8),by,cell,48};};
            const bool ready=!game.busy()&&!job.running();
            if(ui::resource_button(slot(0),0,"反向",state.reverse_remaining(),ready&&id&&game.can_reverse(id))){if(game.reverse(id))save();}
            if(ui::resource_button(slot(1),1,"提示",state.hint_remaining(),ready&&state.hint_remaining()>0)){
                auto rev=game.revision();
                job.start([state,rev]{JobResult r;r.solve=Solver::solve(state);r.revision=rev;return r;});
            }
            if(ui::resource_button(slot(2),2,"撤销",state.undo_remaining(),ready&&game.can_undo())){game.undo();save();}
            if(ui::button({x+w-72,by,72,48},"重置",ui::Button::Danger,ready)){auto r=current;begin(r,campaign_mode);save();}
            campaign_drawer.handle();

        }else if(screen==Screen::Paused){

            const float cx=width*.5f,top=height*.5f-152;
            DrawRectangle(0,0,width,height,Fade(Color{17,20,47,255},.45f));
            ui::GlassScope glass;
            Rectangle modal{cx-235,top,470,304};
            ui::box(modal,theme.panel,26);
            ui::glass_surface(modal,ui::mix(theme.panel,theme.hover,.38f),26);
            ui::glass_surface({cx-25,top+22,50,50},ui::tile_color(0),25,false);
            ui::draw_icon(ui::Icon::Pause,{cx,top+47},theme.accent,24);
            ui::text("已暂停",cx-ui_measure("已暂停",26).x/2,top+81,26);
            auto context=campaign_mode?std::string(chapters[current.chapter])+"  ·  关卡 "+std::to_string(current.number):std::string("自由挑战");
            ui::text(context,cx-ui_measure(context,15).x/2,top+124,15,theme.muted);
            if(ui::action_button({cx-205,top+168,410,50},ui::Icon::Play,"继续游戏")){game.pause(false);screen=Screen::Playing;}
            if(control(cx-205,top+232,199,"重新开始",true,ui::Button::Danger)){auto r=current;begin(r,campaign_mode);save();}
            if(control(cx+6,top+232,199,"保存并返回菜单"))back();

        }else if(screen==Screen::Complete){

            DrawRectangle(0,0,width,height,Fade(BLACK,.24f));ui::box({40,160,650,380},theme.panel,22);DrawText("空间已解构",65,180,28,ink);

            DrawText(("星级："+std::to_string(game.stars())+" / 3").c_str(),65,225,24,ink);

            for(int i=0;i<3;++i)star({480.0f+i*58,237},19,i<game.stars()&&complete_age>i*0.18f?theme.accent:theme.border);
            const auto stats="反向次数："+std::to_string(game.reverse_used())+" / 目标 "+std::to_string(current.reverse_target)+(current.target_optimal?"（已证明最少次数）":"（挑战目标）");DrawText(stats.c_str(),65,265,18,ink);

            DrawText(("失误 "+std::to_string(game.mistakes())+"  提示 "+std::to_string(game.hints_used())+"  撤销 "+std::to_string(game.undos_used())+"  用时（秒） "+std::to_string(static_cast<int>(game.elapsed()))).c_str(),65,300,18,ink);

            if(control(65,345,400,"重新挑战",true,ui::Button::Primary)){auto r=current;begin(r,campaign_mode);save();}

            if(campaign_mode){if(control(65,405,400,"下一关",current.number<25,ui::Button::Primary)){begin(campaign[current.number],true);save();}}
            else if(control(65,405,400,"生成新关卡",!job.running())){auto config=current.config;auto special=current.composite.value_or(CompositeConfig{});if(!current.composite){special.reverse_count=special.lock_count=special.symbiosis_pairs=0;special.restricted_exits=false;}auto seed=std::random_device{}();job.start([config,special,seed]{JobResult r;r.generation=generate_quality(config,seed,special);return r;});screen=Screen::Loading;}

            if(control(65,465,400,"返回菜单",true,ui::Button::Ghost))back();

        }

        if(!notice.empty()&&screen!=Screen::Playing&&screen!=Screen::Main)DrawText(notice.substr(0,110).c_str(),30,height-30,16,ink);

        static Screen previous_screen=screen;static float page_age=1;
        if(previous_screen!=screen){page_age=0;previous_screen=screen;}
        page_age=std::min(1.0f,page_age+dt*5);
        if(page_age<1)DrawRectangle(0,0,width,height,Fade(background,(1-page_age)*.6f));
        ui::end_frame();ui_canvas.end();EndDrawing();
        if(shared_space_smoke&&(shared_stage==1||shared_stage==3||shared_stage==5)){
            auto path=executable/"shared-space-captures";std::filesystem::create_directories(path);
            Image shot{rlReadScreenPixels(GetRenderWidth(),GetRenderHeight()),GetRenderWidth(),GetRenderHeight(),1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};int count=0;auto bytes=ExportImageToMemory(shot,".png",&count);
            const char* name=shared_stage==1?"01-challenge-two.png":shared_stage==3?"02-lab-five.png":"03-challenge-five.png";
            std::ofstream file(path/name,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes),count);UnloadImage(shot);MemFree(bytes);
            if(shared_stage==1){smoke_ok&=workspace.analyze();shared_stage=2;}
            else if(shared_stage==3){workspace.model().enter_challenge();shared_stage=4;}
            else{smoke_ok&=workspace.model().challenge().snapshot().actions.size()==5&&workspace.model().challenge().state().consistent();std::cout<<"shared_space_smoke passed="<<smoke_ok<<" challenge_steps=2 lab_steps=3 returned_steps=5 captures=3\n";break;}
        }
        if(campaign_ui_smoke){
            auto path=executable/"campaign-ui-captures";
            if(frame==60||frame==130||frame==200||frame==250||frame==285||frame==315||frame==345||frame==375){
                std::filesystem::create_directories(path);
                Image shot{rlReadScreenPixels(GetRenderWidth(),GetRenderHeight()),GetRenderWidth(),GetRenderHeight(),1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
                int count=0;auto bytes=ExportImageToMemory(shot,".png",&count);
                const char* name=frame==60?"01-light-1280.png":frame==130?"02-dark-1100.png":frame==200?"03-light-1600.png":frame==250?"04-dark-1920.png":frame==285?"05-chapters.png":frame==315?"06-levels.png":frame==345?"08-settings.png":"07-pause.png";
                std::ofstream file(path/name,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes),count);UnloadImage(shot);MemFree(bytes);
            }
            if(frame==130||frame==200)smoke_ok&=campaign_drawer.open();
            if(frame==380){smoke_ok&=game.state().consistent()&&game.snapshot().actions.empty()&&current.number==19;std::cout<<"campaign_ui_smoke passed="<<smoke_ok<<" captures=8 state_unchanged=1\n";break;}
        }
        if(editor_smoke){screen=Screen::Sandbox;bool verified=workspace.editor_smoke(frame);if(frame>30&&verified){Image shot{rlReadScreenPixels(GetRenderWidth(),GetRenderHeight()),GetRenderWidth(),GetRenderHeight(),1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};int n=0;auto bytes=ExportImageToMemory(shot,".png",&n);std::ofstream file(executable/"editor-smoke.png",std::ios::binary);file.write(reinterpret_cast<const char*>(bytes),n);MemFree(bytes);UnloadImage(shot);std::cout<<"editor_smoke passed=1 verified_saved=1 challenge_isolated=1\n";break;}if(frame>1000){smoke_ok=false;break;}}
        if(v2_smoke){
            static std::filesystem::path evidence=executable/(resize_smoke?"scale-captures":ux_smoke?"ux-captures":"v2-captures");
            if(frame==0){std::filesystem::create_directories(evidence);if(resize_smoke)SetWindowSize(1280,800);}
            auto capture=[&](const char* name){
                // raylib 5.5 TakeScreenshot scales the framebuffer twice on Windows HiDPI.
                // Read the actual framebuffer once, without cropping or altering its pixels.
                Image shot{rlReadScreenPixels(GetRenderWidth(),GetRenderHeight()),GetRenderWidth(),GetRenderHeight(),1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
                int count=0;auto bytes=ExportImageToMemory(shot,".png",&count);std::ofstream file(evidence/name,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes),count);UnloadImage(shot);MemFree(bytes);
            };
            if(frame==24){
                smoke_ok&=brand_font.texture.id&&brand_small_font.texture.id&&heading_font.texture.id&&mono_font.texture.id;
                smoke_ok&=GetGlyphIndex(ui_font,0x7a7a)!=GetGlyphIndex(ui_font,0x10ffff); // 空 is real, not replacement.
                smoke_ok&=std::abs(ui_measure("1111",18,TypeRole::Numeric).x-ui_measure("8888",18,TypeRole::Numeric).x)<.01f;
                capture("01-home-light.png");
            }
            if(frame==25){if(resize_smoke)SetWindowSize(1600,1000);workspace.open();screen=Screen::Sandbox;}
            if(frame==65)capture("02-config-light.png");
            if(frame==66){if(resize_smoke)SetWindowSize(1920,1080);workspace.play();}
            if(frame==115)capture("03-challenge-light.png");
            if(frame==116){auto p=Solver::solve(workspace.model().challenge().state());if(!p.actions.empty()){auto a=p.actions.front();if(a.kind==ActionKind::Reverse)workspace.model().challenge().reverse(a.arrow_id);else workspace.model().challenge().request_extract(a.arrow_id);}}
            if(!ux_smoke&&frame==150)workspace.toggle_spatial();
            if(!ux_smoke&&frame==245){smoke_ok&=workspace.spatial_open();capture("11-spatial-free.png");}
            if(!ux_smoke&&frame==246)workspace.toggle_spatial();
            if(frame==300){smoke_ok&=workspace.analyze();if(ux_smoke){workspace.algorithm_mode(1);workspace.model().lab().analyze_topology();}else workspace.model().lab().analyze();}
            if(ux_smoke&&frame==330&&!workspace.model().lab().busy())workspace.model().lab().step_event();
            if(frame==338&&!workspace.model().lab().busy())workspace.model().lab().play_events();
            if(frame==350)capture("04-lab-light.png");
            if(frame==351){workspace.model().lab().pause();if(resize_smoke)SetWindowSize(1100,760);settings.dark=true;}
            if(frame==390)capture("05-lab-dark.png");
            if(frame==391){workspace.model().enter_challenge();}
            if(frame==430)capture("06-challenge-dark.png");
            if(frame==431){SetWindowSize(ux_smoke?1280:1100,ux_smoke?800:760);workspace.configure(true,true);}
            if(frame==480)capture(ux_smoke?"07-config-dark.png":"07-config-small-dark.png");
            if(frame==481){SetWindowSize(ux_smoke?1280:1600,ux_smoke?800:900);screen=Screen::Main;}
            if(frame==530)capture(ux_smoke?"08-home-dark.png":"08-home-large-dark.png");
            static int phase=0,settled=0;static std::size_t original_actions=0;static Camera3D retained{};
            if(frame==115){retained=workspace.camera().camera();}
            if(frame==300)original_actions=workspace.model().challenge().snapshot().actions.size();
            if(frame==390){smoke_ok&=Vector3Distance(retained.position,workspace.camera().camera().position)<.0001f;smoke_ok&=workspace.model().challenge().snapshot().actions.size()==original_actions;}
            if(frame==540){screen=Screen::Sandbox;workspace.play();phase=1;}
            if(frame>540&&phase==1){auto& g=workspace.model().challenge();if(!g.complete()&&!g.busy()){
                auto solve=Solver::solve(g.state());smoke_ok&=solve.status==SolveStatus::SOLVED;if(!solve.actions.empty()){auto a=solve.actions.front();if(a.kind==ActionKind::Reverse)g.reverse(a.arrow_id);else g.request_extract(a.arrow_id);}
            }if(g.complete()&&++settled>25){capture("09-inline-report-dark.png");phase=2;settled=0;
                GenerationConfig config;config.dimensions={3,3,3};config.min_length=2;config.max_length=4;config.target_fill=.2;CompositeConfig special;special.reverse_count=special.lock_count=special.symbiosis_pairs=0;special.restricted_exits=false;smoke_ok&=workspace.model().generate(config,special,105);
            }}
            if(phase==2&&!workspace.model().generating()&&++settled>40){capture("10-generated-space-dark.png");smoke_ok&=workspace.model().epoch()==2&&workspace.model().challenge().state().consistent();if(lab_clarity_smoke){
                GenerationConfig c;c.dimensions={8,8,8};c.min_length=4;c.max_length=10;c.target_fill=.35;c.max_attempts=5000;
                auto generated=LevelGenerator::generate(c,77);smoke_ok&=generated.status==GenerationStatus::Success;
                if(!generated.level){smoke_ok=false;break;}
                LevelRecord r;r.seed=generated.seed;r.config=c;r.level=*generated.level;r.reference=generated.reference_actions;
                workspace.model().use_design(r);workspace.play();workspace.analyze();workspace.algorithm_mode(2);phase=3;settled=0;
            }else{std::cout<<"v2_workspace_smoke passed="<<smoke_ok<<" captures="<<(ux_smoke?10:11)<<" generated_verified="<<(workspace.model().epoch()==2)<<" camera_retained=1 trace_observation_preserved_progress=1\n";break;}}
            if(lab_clarity_smoke&&phase==3&&++settled>40){capture("11-search-limit-dark.png");settings.dark=false;phase=4;settled=0;}
            if(lab_clarity_smoke&&phase==4&&++settled>40){capture("12-search-limit-light.png");smoke_ok&=workspace.model().record().level.arrows.size()>SearchLimits{}.max_arrows&&!workspace.model().lab().busy()&&!workspace.model().lab().analysis()&&workspace.model().challenge().snapshot().actions.empty();workspace.algorithm_mode(0);workspace.lab_details_smoke(1);phase=5;settled=0;}
            if(lab_clarity_smoke&&phase==5&&++settled>30){
                capture("13-occupancy.png");workspace.lab_details_smoke(2);phase=6;settled=0;
            }
            if(lab_clarity_smoke&&phase==6&&++settled>30){
                capture("14-adjacency.png");
                std::cout<<"lab_clarity_smoke passed="<<smoke_ok<<" oversized_search_idle=1 challenge_isolated=1 captures=14\n";break;}
            if(frame>5000){smoke_ok=false;std::cout<<"v2_workspace_smoke passed=0 phase="<<phase<<'\n';break;}
        }
        ++frame;

    }

    if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete)save();

    if(screen==Screen::Sandbox&&workspace.model().started()){try{store.save_session(workspace.model().record(),workspace.model().challenge(),false);}catch(...) {}}
    ui_canvas.release();workspace.release();job.cancel();ui_feedback={};audio.release();menu_view.release();game_view.release();lab.release();unload_ui_font();SceneRenderer::release_shader();CloseWindow();return smoke&&!smoke_ok?1:0;

}

}

