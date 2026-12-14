#include "rendering/prototype.h"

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
    DrawText(label,int(r.x),int(r.y),20,theme.ink);DrawText((std::to_string(int(value*100))+"%").c_str(),int(r.x+r.width)-48,int(r.y),18,theme.muted);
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

    Screen screen=Screen::Main;int chapter=0,hover=0,focus=-1;bool xray=settings.xray,campaign_mode=false,awarded=false;

    std::vector<LevelRecord> showcases;for(int i=1;i<=3;++i){try{showcases.push_back(SaveStore::read_level(executable/"data"/"showcases"/(std::to_string(i)+".json")));}catch(...) {}}

    GameController preview(showcases.empty()?prototype_level():showcases.back().level);CameraController preview_camera(preview.state().level().dimensions);SceneViewport menu_view,game_view;AlgorithmLabView lab(preview.state().level());
    if(campaign.size()==25)lab.examples({preview.state().level(),campaign[10].level,campaign[20].level});

    SandboxWorkspace workspace(showcases.empty()?LevelRecord{0,0,105,"",GenerationConfig{}, {},preview.state().level()}:showcases.back());
    bool workspace_restored=false;std::size_t workspace_epoch=0,workspace_revision=0;
    workspace.design_path(executable/((smoke||v2_inspect)?"smoke-saves":"saves")/"design.json");
    Parameters parameters;BackgroundJob job;GameController game;LevelRecord current;CameraController camera(game.state().level().dimensions);SceneRenderer renderer;

    std::size_t cycle=0;Vector2 last_mouse{};std::string notice=warning;int frame=0;int lab_phase=0;bool smoke_ok=true;float shown_progress=0,complete_age=0;bool presentation_cleared=false;bool lab_return_play=false;int shared_stage=0,shared_wait=0;bool reopened_challenge=false,reopened_lab=false;

    SceneClick reverse_click;
    auto begin=[&](LevelRecord record,bool mainline){job.cancel();current=std::move(record);campaign_mode=mainline;game=GameController(current.level);game.targets(current.reverse_target,current.mistake_target);camera=CameraController(current.level.dimensions);reverse_click.cancel();awarded=false;notice.clear();shown_progress=0;complete_age=0;screen=Screen::Playing;};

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

            }else if(result->solve){const auto hint=game.accept_hint(std::move(*result->solve),result->revision);notice=game.message();if(hint.action)hover=hint.action->arrow_id;save();}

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
        const Rectangle playing_area{16,142,float(display::width()-310),float(display::height()-270)};
        if(screen==Screen::Playing){

            const auto scene_mouse=display::mouse();const bool scene_input=CheckCollisionPointRec(scene_mouse,playing_area);

            camera.update(scene_input);const auto mouse=display::mouse();if(Vector2Distance(mouse,last_mouse)>2)cycle=0;last_mouse=mouse;

            const auto hits=MousePicker::hits(SceneViewport::ray(mouse,camera.camera(),playing_area),game.state());hover=hits.empty()||!scene_input?0:hits[xray?cycle%hits.size():0];

            if(mouse.y>140&&mouse.y<display::height()-130&&hover&&!job.running()&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)&&!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)){

                audio.play(Cue::Select);if(game.request_extract(hover))save();

            }

            int reverse_arrow=reverse_click.update(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT),IsMouseButtonDown(MOUSE_BUTTON_RIGHT),IsMouseButtonReleased(MOUSE_BUTTON_RIGHT),scene_input&&IsWindowFocused()&&!game.busy()&&!job.running(),mouse,hover,IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsMouseButtonDown(MOUSE_BUTTON_MIDDLE));
            if(reverse_arrow){if(game.can_reverse(reverse_arrow)){audio.play(Cue::Select);if(game.reverse(reverse_arrow))save();}else notice="当前箭头不可反向或次数已用完";}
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
            hover=5;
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

        if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete)game_view.draw(renderer,game,camera.camera(),playing_area,hover,xray,settings.dark);

        if(screen==Screen::Chapters||screen==Screen::Levels){preview_camera.orbit({dt*6,0});menu_view.draw(renderer,preview,preview_camera.camera(),{550,145,float(width-580),float(height-180)},0,false,settings.dark,true);}
        if(screen!=Screen::Sandbox&&screen!=Screen::Main){DrawRectangle(0,0,width,135,background);DrawText("UNWEAVE",30,22,30,ink);DrawText("解构空间",235,32,17,ink);}

        auto control=[&](float x,float y,float w,const std::string& label,bool enabled=true,ui::Button style=ui::Button::Secondary){return button({x,y,w,style==ui::Button::Primary?48.0f:44.0f},label,enabled,style);};

        if(screen==Screen::Main){
            const float left=width*.07f,brandY=height*.24f;
            DrawRectangle(0,0,width,76,theme.panel);DrawLine(0,75,width,75,theme.border);
            ui::text("UNWEAVE.",left,25,24);ui::label("解构空间",left+210,31);
            if(ui::button({float(width-260),18,90,40},"玩法",ui::Button::Text))screen=Screen::Help;
            if(ui::button({float(width-158),18,90,40},"设置",ui::Button::Text))screen=Screen::Settings;
            preview_camera.orbit({dt*7,0});
            Rectangle hero{float(width)*.46f,110,float(width)*.52f,float(height)-158};
            menu_view.draw(renderer,preview,preview_camera.camera(),hero,0,false,settings.dark,true);
            ui::text("THE ART OF UNRAVELING",left,brandY-37,13,theme.accent);
            int brandSize=std::min(92,int(width*.068f));ui::text("UNWEAVE",left,brandY,brandSize);ui::text(".",left+MeasureTextEx(brand_font.texture.id?brand_font:ui_font,"UNWEAVE",float(brandSize),.5f).x+2,brandY,brandSize,theme.accent);
            ui::text("在交错之中，寻找秩序。",left,brandY+105,26);
            ui::label("三维空间 · 解谜 · 算法探索",left,brandY+151);
            float ew=std::min(410.0f,width*.35f),ey=brandY+207;
            if(ui::entry({left,ey,ew,94},"home-campaign","主线闯关","CAMPAIGN / 循序探索空间规则",true,campaign.size()==25))screen=Screen::Chapters;
            if(ui::entry({left,ey+112,ew,94},"home-sandbox","自由解构","SANDBOX / 创造、挑战与算法探索",false)){
                if(!workspace_restored&&saved&&!saved->campaign){workspace.restore(*saved);workspace_restored=true;}
                workspace.open();workspace_restored=true;screen=Screen::Sandbox;
            }

            DrawLineEx({left,float(height-58)},{float(width)-left,float(height-58)},1,theme.border);
            ui::label("UNWEAVE / V2.0",left,height-34);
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
            ui::text("在交错之中，寻找秩序",80,165,36);
            ui::text("观察空间，选择箭头，沿头部方向完整抽离。",80,235,22);
            ui::label("右键拖动旋转 · 中键平移 · 滚轮缩放 · F 复位 · X 透视",80,290);
            ui::label("左键单击抽离 · 右键单击反向；自由挑战也可用空格抽离选中箭头。",80,330);
            ui::label("反向交换头尾；钥匙解除锁定；共生组同步抽离；限制出口需观察边界。",80,370);
            ui::label("自由挑战与实验室共享进度；抽离、反向及解操作回放会同步。",80,410);
            if(ui::button({80,490,240,44},"返回首页",ui::Button::Primary))screen=Screen::Main;
        }else if(screen==Screen::Lab){
            if(lab.draw(dt,settings.dark)){screen=lab_return_play?Screen::Playing:Screen::Overview;game.pause(!lab_return_play);notice.clear();}
        }else if(screen==Screen::Chapters){

            if(saved&&saved->campaign&&control(80,565,440,"继续主线挑战")){current=saved->record;campaign_mode=true;game=GameController::restore(saved->snapshot);game.pause(false);camera=CameraController(current.level.dimensions);awarded=game.complete();screen=Screen::Playing;}
            for(int i=0;i<5;++i)if(control(80,165.0f+i*62,440,std::to_string(i+1)+"  "+chapters[i],progress.unlocked(i*5))){chapter=i;screen=Screen::Levels;}

            if(control(80,500,200,"返回",true,ui::Button::Ghost))screen=Screen::Main;

        }else if(screen==Screen::Levels){

            DrawText(chapters[chapter],80,145,24,ink);

            for(int i=0;i<5;++i){int index=chapter*5+i;std::string label="关卡 "+std::to_string(index+1)+"   星级 "+std::to_string(progress.stars[index]);

                if(control(80,190.0f+i*60,450,label,progress.unlocked(index))){begin(campaign[index],true);save();}}

            if(control(80,520,200,"章节选择",true,ui::Button::Ghost))screen=Screen::Chapters;

        }else if(screen==Screen::Overview){
            DrawText("解构实验室 · 空间概览",50,135,28,ink);
            const auto d=current.level.dimensions;
            DrawText(("种子 "+std::to_string(current.seed)+" · 尺寸 "+std::to_string(d.x)+" × "+std::to_string(d.y)+" × "+std::to_string(d.z)+" · 箭头 "+std::to_string(current.level.arrows.size())).c_str(),50,182,20,ink);
            camera.orbit({dt*6,0});game_view.draw(renderer,game,camera.camera(),{440,230,float(width-470),float(height-280)},0,xray,settings.dark,true);
            if(control(50,250,350,"自由挑战 / 继续挑战")){game.pause(false);screen=Screen::Playing;}
            if(control(50,315,350,"算法分析与解构报告",!lab.model().busy())){lab.load(game.state());lab_return_play=false;screen=Screen::Lab;}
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
            panel({60,150,470,float(height-220)});panel({560,150,float(width-590),float(height-220)});
            DrawText("外观与交互",80,178,24,ink);DrawText("声音",590,178,24,ink);
            volume_slider({590,230,float(width-660),50},"背景音乐",settings.music_volume);
            volume_slider({590,330,float(width-660),50},"操作音效",settings.sound_volume);
            if(control(590,430,220,"试听音效"))audio.play(Cue::Unlock);
            DrawText(!audio.ready()?"音频设备不可用，当前静音":audio.piano_loaded()?"钢琴背景音乐 · 柔和提示音":"背景音乐加载失败；提示音仍可使用",590,485,18,theme.muted);
            DrawText("Gymnopedie No. 1 · Kevin MacLeod",590,515,16,theme.muted);
            DrawText("incompetech.com · CC BY 4.0",590,540,16,theme.muted);
            if(control(590,575,290,"音乐来源与授权"))OpenURL("https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100787");
            DrawText("两个音量独立保存；拖动滑块可实时试听。",590,630,16,theme.muted);


            ui::text("深色主题",80,238,18);ui::toggle({440,238,48,28},settings.dark);
            ui::text("默认空间透视",80,294,18);if(ui::toggle({440,294,48,28},settings.xray))xray=settings.xray;
            ui::text("动画速度",80,350,18);ui::text(std::to_string(settings.animation_speed).substr(0,3)+"×",400,350,18);
            ui::slider({80,389,408,30},settings.animation_speed,.5f,2.0f,"settings-animation-speed");
            ui::label("窗口尺寸",80,450);ui::box({76,482,416,50},theme.background,8);
            if(ui::segment({80,486,194,42},"1280 × 800",settings.width==1280)){settings.width=1280;settings.height=800;SetWindowSize(settings.width,settings.height);}
            if(ui::segment({286,486,202,42},"1600 × 900",settings.width==1600)){settings.width=1600;settings.height=900;SetWindowSize(settings.width,settings.height);}
            if(ui::button({80,float(height-110),408,48},"保存设置并返回",ui::Button::Primary)){try{store.save_settings(settings);screen=Screen::Main;}catch(const std::exception& e){notice=e.what();}}

        }else if(screen==Screen::Playing){

            DrawText((campaign_mode?std::string(chapters[current.chapter])+" · 关卡 "+std::to_string(current.number):"解构实验室 · 种子 "+std::to_string(current.seed)).c_str(),30,65,20,ink);

            if(control(width-245.0f,48,215,"暂停 / Esc",true,ui::Button::Ghost)){game.pause(true);screen=Screen::Paused;save();}
            ui::GlassScope campaign_glass;
            float px=float(width-285),pw=265;
            Rectangle sidebar{px,145,pw,float(height-280)};
            ui::glass_surface(sidebar,ui::mix(theme.panel,theme.hover,.14f),18);
            ui::text("操作资源",px+18,162,20);
            const char* resource_labels[]={"反向","提示","撤销"};
            int resource_values[]={game.state().reverse_remaining(),game.state().hint_remaining(),game.state().undo_remaining()};
            for(int i=0;i<3;++i){
                float cw=(pw-48)/3,rx=px+16+i*(cw+8);
                ui::glass_surface({rx,200,cw,78},ui::mix(theme.background,theme.panel,.38f),12,false);
                auto name=std::string(resource_labels[i]),value=std::to_string(resource_values[i]);
                ui::text(name,rx+(cw-ui_measure(name,14).x)/2,208,14,theme.muted);
                ui::text(value,rx+(cw-ui_measure(value,22).x)/2,235,22,resource_values[i]?ink:theme.muted);
            }
            ui::text("当前选中",px+18,300,16);
            if(hover){
                const auto& a=*std::find_if(game.state().level().arrows.begin(),game.state().level().arrows.end(),[&](const auto& a){return a.id==hover;});
                ui::glass_surface({px+16,337,pw-32,156},ui::mix(theme.background,theme.panel,.6f),12,false);
                DrawCircleV({px+33,360},5,VisualStyle::identity(hover));
                ui::text("箭头 "+std::to_string(hover),px+48,345,18);
                ui::text(a.reversible?"允许反向":"固定方向",px+30,380,18,theme.muted);
                ui::text(a.symbiosis_group?"共生组 "+std::to_string(*a.symbiosis_group):"独立箭头",px+30,410,18,theme.muted);
                std::string keys="钥匙：";for(int id:a.key_ids)keys+=std::to_string(id)+" ";
                ui::wrapped(a.key_ids.empty()?"无钥匙约束":keys,px+30,440,pw-60,14,theme.muted);
                auto motion=MovementEngine::simulate(game.state(),hover);
                auto message=motion.success?std::string("可完整抽离"):motion.blocking_arrow?"被箭头 "+std::to_string(*motion.blocking_arrow)+" 阻挡":"当前运动约束阻挡";
                ui::wrapped(message,px+18,510,pw-36,14,theme.accent);
            }else{
                ui::glass_surface({px+16,337,pw-32,95},ui::mix(theme.background,theme.panel,.6f),12,false);
                ui::draw_icon(ui::Icon::Help,{px+35,362},theme.accent,18);
                ui::wrapped("悬停箭头查看属性",px+52,350,pw-84,14,theme.muted);
                ui::wrapped("选择箭头以尝试抽离",px+30,385,pw-60,12,theme.muted);
            }
            auto removed=std::count_if(game.state().arrows().begin(),game.state().arrows().end(),[](auto a){return a.removed;});float target=float(removed)/std::max(std::size_t(1),game.state().arrows().size());shown_progress+=(target-shown_progress)*(1-std::exp(-10*dt));
            DrawText(("解构进度 "+std::to_string(removed)+" / "+std::to_string(game.state().arrows().size())).c_str(),30,100,16,theme.muted);ui::box({200,108,float(width-520),5},theme.hover,3);ui::box({200,108,std::max(1.0f,(width-520)*shown_progress),5},theme.accent,3);

            float toolbar_width=playing_area.width-18,by=float(height-112);
            ui::glass_surface({25,by-6,toolbar_width,58},ui::mix(theme.panel,theme.hover,.10f),16);
            if(ui::button({33,by,140,44},"提示",ui::Button::Secondary,!game.busy()&&!job.running()&&game.state().hint_remaining()>0)){auto state=game.state();auto rev=game.revision();job.start([state,rev]{JobResult r;r.solve=Solver::solve(state);r.revision=rev;return r;});}
            ui::tooltip({33,by,140,44},"campaign-hint-tip","提示 · H");
            if(ui::button({183,by,120,44},"撤销",ui::Button::Secondary,!job.running()&&game.can_undo())){game.undo();save();}
            ui::tooltip({183,by,120,44},"campaign-undo-tip","撤销 · Ctrl+Z");
            DrawLineEx({321,by+10},{321,by+34},1,theme.border);
            if(ui::icon_button({339,by+2,40,40},ui::Icon::Camera,"恢复默认视角 · F"))camera.reset();
            if(ui::icon_button({385,by+2,40,40},ui::Icon::Xray,"空间透视 · X",true,"campaign-xray",xray))xray=!xray;
            ui::icon_button({431,by+2,40,40},ui::Icon::Help,"左键抽离 · 右键单击反向 · 右键拖动旋转 · 中键平移 · 滚轮缩放");
            if(ui::button({25+toolbar_width-118,by,110,44},"重置",ui::Button::Danger)){auto r=current;begin(r,campaign_mode);save();}

            float side_bottom=sidebar.y+sidebar.height;
            if(!campaign_mode&&ui::button({px+16,side_bottom-64,pw-32,44},"分析当前剩余空间",ui::Button::Primary,!game.busy()&&!job.running()&&!lab.model().busy())){game.pause(true);lab.load(game.state());lab_return_play=true;screen=Screen::Lab;}
            if(campaign_mode){
                ui::label("关卡种子",px+18,side_bottom-51);
                ui::text(ui::ellipsis(std::to_string(current.seed),pw-100,13),px+18,side_bottom-29,13,theme.muted);
                if(ui::icon_button({px+pw-56,side_bottom-54,40,40},ui::Icon::Copy,"复制关卡种子"))SetClipboardText(std::to_string(current.seed).c_str());
            }
            ui::text(ui::ellipsis(job.running()?"正在后台求解…":game.message(),playing_area.width-30,16),30,height-48,16,theme.accent);


        }else if(screen==Screen::Paused){

            panel({40,160,530,360});DrawText("已暂停",65,180,28,ink);

            if(control(65,235,440,"继续游戏",true,ui::Button::Primary)){game.pause(false);screen=Screen::Playing;}

            if(control(65,295,440,"重新开始",true,ui::Button::Danger)){auto r=current;begin(r,campaign_mode);save();}

            if(control(65,355,440,"保存并返回菜单"))back();

        }else if(screen==Screen::Complete){

            panel({40,160,650,410});DrawText("空间已解构",65,180,28,ink);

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
            if(frame==60||frame==130||frame==200||frame==250){
                std::filesystem::create_directories(path);
                Image shot{rlReadScreenPixels(GetRenderWidth(),GetRenderHeight()),GetRenderWidth(),GetRenderHeight(),1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
                int count=0;auto bytes=ExportImageToMemory(shot,".png",&count);
                const char* name=frame==60?"01-light-1280.png":frame==130?"02-dark-1100.png":frame==200?"03-light-1600.png":"04-dark-1920.png";
                std::ofstream file(path/name,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes),count);UnloadImage(shot);MemFree(bytes);
            }
            if(frame==260){smoke_ok&=game.state().consistent()&&game.snapshot().actions.empty()&&current.number==19;std::cout<<"campaign_ui_smoke passed="<<smoke_ok<<" captures=4 state_unchanged=1\n";break;}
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
            if(frame==300){smoke_ok&=workspace.analyze();if(ux_smoke){workspace.algorithm_mode(1);workspace.model().lab().analyze_topology();}else workspace.model().lab().analyze();}
            if(ux_smoke&&frame==330&&!workspace.model().lab().busy())workspace.model().lab().step_event();
            if(frame==338&&!workspace.model().lab().busy())workspace.model().lab().play_events();
            if(frame==350)capture("04-lab-light.png");
            if(frame==351){workspace.model().lab().pause();if(resize_smoke)SetWindowSize(1100,760);settings.dark=true;}
            if(frame==390)capture("05-lab-dark.png");
            if(frame==391){workspace.model().enter_challenge();}
            if(frame==430)capture("06-challenge-dark.png");
            if(frame==431){SetWindowSize(ux_smoke?1280:1100,ux_smoke?800:760);workspace.configure(true);}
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
            }else{std::cout<<"v2_workspace_smoke passed="<<smoke_ok<<" captures=10 generated_verified="<<(workspace.model().epoch()==2)<<" camera_retained=1 trace_observation_preserved_progress=1\n";break;}}
            if(lab_clarity_smoke&&phase==3&&++settled>40){capture("11-search-limit-dark.png");settings.dark=false;phase=4;settled=0;}
            if(lab_clarity_smoke&&phase==4&&++settled>40){capture("12-search-limit-light.png");smoke_ok&=workspace.model().record().level.arrows.size()>SearchLimits{}.max_arrows&&!workspace.model().lab().busy()&&!workspace.model().lab().analysis()&&workspace.model().challenge().snapshot().actions.empty();std::cout<<"lab_clarity_smoke passed="<<smoke_ok<<" oversized_search_idle=1 challenge_isolated=1 captures=12\n";break;}
            if(frame>5000){smoke_ok=false;std::cout<<"v2_workspace_smoke passed=0 phase="<<phase<<'\n';break;}
        }
        ++frame;

    }

    if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete)save();

    if(screen==Screen::Sandbox&&workspace.model().started()){try{store.save_session(workspace.model().record(),workspace.model().challenge(),false);}catch(...) {}}
    ui_canvas.release();workspace.release();job.cancel();ui_feedback={};audio.release();menu_view.release();game_view.release();lab.release();unload_ui_font();SceneRenderer::release_shader();CloseWindow();return smoke&&!smoke_ok?1:0;

}

}

