#include "rendering/prototype.h"

#include "application/storage.h"

#include "application/quality.h"

#include "rendering/theme.h"
#include "rendering/audio.h"
#include "rendering/scene_viewport.h"
#include "rendering/algorithm_lab_view.h"

#include "application/background_job.h"

#include "raymath.h"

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

enum class Screen { Main, Chapters, Levels, Infinite, Settings, Playing, Paused, Complete, Loading, Lab, Overview };

const char* chapters[]={"初见空间","交错迷宫","逆转循环","共生秩序","空间边界"};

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

bool button(Rectangle r,const std::string& text,bool enabled=true){return ui_button(r,text,enabled);}

void volume_slider(Rectangle r,const char* label,float& value){
    DrawText(label,int(r.x),int(r.y),20,theme.ink);DrawText((std::to_string(int(value*100))+"%").c_str(),int(r.x+r.width)-48,int(r.y),18,theme.muted);
    Rectangle track{r.x,r.y+34,r.width,6};DrawRectangleRounded(track,1,6,theme.disabled);DrawRectangleRounded({track.x,track.y,std::max(1.0f,track.width*value),track.height},1,6,theme.accent);DrawCircle(int(track.x+value*track.width),int(track.y)+3,8,theme.accent);
    if(CheckCollisionPointRec(GetMousePosition(),{r.x-8,r.y+20,r.width+16,34})&&IsMouseButtonDown(MOUSE_BUTTON_LEFT))value=std::clamp((GetMouseX()-track.x)/track.width,0.0f,1.0f);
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

    const bool presentation_smoke=argc>1 && std::string(argv[1])=="--presentation-smoke";
    const bool unified_smoke=argc>1 && std::string(argv[1])=="--unified-smoke";
    const bool lab_smoke=argc>1 && std::string(argv[1])=="--lab-smoke";
    const bool smoke=unified_smoke||presentation_smoke||lab_smoke||(argc>1 && std::string(argv[1])=="--smoke");

    const auto executable=std::filesystem::path(GetApplicationDirectory());

    if(argc>2 && std::string(argv[1])=="--export-campaign"){export_campaign(std::filesystem::u8path(argv[2]));return 0;}

    SaveStore store(executable/(smoke?"smoke-saves":"saves"));

    std::string warning;auto progress=store.load_progress(warning);auto settings=store.load_settings(warning);

    std::vector<LevelRecord> campaign;

    try{campaign=load_campaign(executable/"data"/"levels");}catch(const std::exception& e){warning=std::string("主线数据不可用：")+e.what();}

    auto saved=store.load_session(warning);

    SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_WINDOW_RESIZABLE|FLAG_WINDOW_HIGHDPI|(smoke?FLAG_WINDOW_HIDDEN:0));

    InitWindow(settings.width,settings.height,"UNWEAVE - Unweave Space");if(!IsWindowReady())return 1;

    #ifdef _WIN32
    ImmAssociateContext(GetWindowHandle(),nullptr);
#endif
    load_ui_font(executable);AudioDirector audio(executable/"data"/"audio"/"gymnopedie-no-1.mp3");ui_feedback=[&]{audio.play(Cue::Select);};

    SetWindowMinSize(1100,760);SetExitKey(KEY_NULL);SetTargetFPS(smoke?0:60);

    Screen screen=Screen::Main;int chapter=0,hover=0,focus=-1;bool reverse_mode=false,xray=settings.xray,campaign_mode=false,awarded=false;

    std::vector<LevelRecord> showcases;for(int i=1;i<=3;++i){try{showcases.push_back(SaveStore::read_level(executable/"data"/"showcases"/(std::to_string(i)+".json")));}catch(...) {}}

    GameController preview(showcases.empty()?prototype_level():showcases[0].level);CameraController preview_camera(preview.state().level().dimensions);SceneViewport menu_view,game_view;AlgorithmLabView lab(preview.state().level());
    if(campaign.size()==25)lab.examples({preview.state().level(),campaign[10].level,campaign[20].level});

    Parameters parameters;BackgroundJob job;GameController game;LevelRecord current;CameraController camera(game.state().level().dimensions);SceneRenderer renderer;

    std::size_t cycle=0;Vector2 last_mouse{};std::string notice=warning;int frame=0;int lab_phase=0;bool smoke_ok=true;float shown_progress=0,complete_age=0;bool presentation_cleared=false;bool lab_return_play=false;

    auto begin=[&](LevelRecord record,bool mainline){job.cancel();current=std::move(record);campaign_mode=mainline;game=GameController(current.level);game.targets(current.reverse_target,current.mistake_target);camera=CameraController(current.level.dimensions);reverse_mode=false;awarded=false;notice.clear();shown_progress=0;complete_age=0;screen=Screen::Playing;};

    auto save=[&](){try{store.save_session(current,game,campaign_mode);saved=store.load_session(warning);}catch(const std::exception& e){notice=e.what();}};

    auto back=[&](){job.cancel();if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete){save();game.pause(true);}screen=Screen::Main;focus=-1;notice.clear();};

    while(!WindowShouldClose()){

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

        while(screen!=Screen::Lab&&(key=GetKeyPressed())!=0){

            if(key==KEY_ESCAPE)escape=true;

            if(screen==Screen::Playing){

                if(key==KEY_X)xray=!xray;if(key==KEY_F)camera.reset();if(key==KEY_R&&!game.busy()&&!job.running())reverse_mode=!reverse_mode;

                if(key==KEY_TAB&&xray)++cycle;

                if(key==KEY_Z&&(IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL))&&!job.running()){game.undo();save();}

                if(key==KEY_H&&!job.running()&&!game.busy()&&game.state().hint_remaining()>0){auto state=game.state();auto rev=game.revision();job.start([state,rev]{JobResult r;r.solve=Solver::solve(state);r.revision=rev;return r;});}

            }

            if(screen==Screen::Infinite&&focus>=0&&key==KEY_BACKSPACE&&!parameters.fields[focus].empty())parameters.fields[focus].pop_back();

        }

        for(int c=GetCharPressed();c!=0;c=GetCharPressed())if(screen==Screen::Infinite&&focus>=0&&((c>='0'&&c<='9')||c=='.')&&parameters.fields[focus].size()<12)parameters.fields[focus]+=static_cast<char>(c);

        if(escape){if(screen==Screen::Playing){game.pause(true);screen=Screen::Paused;save();}else if(screen==Screen::Paused){game.pause(false);screen=Screen::Playing;}else back();}

        const Rectangle playing_area{16,142,float(GetScreenWidth()-310),float(GetScreenHeight()-270)};
        if(screen==Screen::Playing){

            const auto scene_mouse=GetMousePosition();const bool scene_input=CheckCollisionPointRec(scene_mouse,playing_area);

            camera.update(scene_input);const auto mouse=GetMousePosition();if(Vector2Distance(mouse,last_mouse)>2)cycle=0;last_mouse=mouse;

            const auto hits=MousePicker::hits(SceneViewport::ray(mouse,camera.camera(),playing_area),game.state());hover=hits.empty()||!scene_input?0:hits[xray?cycle%hits.size():0];

            if(mouse.y>140&&mouse.y<GetScreenHeight()-130&&hover&&!job.running()&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){

                audio.play(Cue::Select);if(reverse_mode){if(game.reverse(hover))save();}else if(game.request_extract(hover))save();

            }

            const auto revision=game.revision();game.update(dt,settings.animation_speed);

            if(revision!=game.revision())save();

            if(game.complete()){

                if(!awarded){if(campaign_mode&&progress.unlocked(current.number-1)){progress.record(current.number-1,game.stars());try{store.save_progress(progress);}catch(const std::exception& e){notice=e.what();}}awarded=true;save();}

                screen=Screen::Complete;

            }

        }

        if(smoke&&!unified_smoke&&!lab_smoke&&!presentation_smoke){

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

        theme=make_theme(settings.dark);BeginDrawing();ClearBackground(background);

        const int width=GetScreenWidth(),height=GetScreenHeight();

        if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete)game_view.draw(renderer,game,camera.camera(),playing_area,hover,xray,settings.dark);

        if(screen==Screen::Chapters||screen==Screen::Levels){preview_camera.orbit({dt*6,0});menu_view.draw(renderer,preview,preview_camera.camera(),{550,145,float(width-580),float(height-180)},0,false,settings.dark,true);}
        DrawRectangle(0,0,width,135,background);DrawText("UNWEAVE",30,22,30,ink);DrawText("解构空间",235,32,17,ink);

        auto control=[&](float x,float y,float w,const std::string& label,bool enabled=true){return button({x,y,w,44},label,enabled);};

        if(screen==Screen::Main){

            preview_camera.orbit({dt*9,0});

            menu_view.draw(renderer,preview,preview_camera.camera(),{490,135,float(width-514),float(height-160)},0,false,settings.dark,true);

            DrawRectangle(0,0,490,height,background);

            DrawText("UNWEAVE",65,65,46,ink);DrawText("解构空间",68,125,28,ink);

            DrawText("在交错之中，寻找秩序",68,177,19,ink);

            if(control(65,240,350,"主线闯关 CAMPAIGN",campaign.size()==25))screen=Screen::Chapters;

            if(control(65,298,350,"解构实验室 LABORATORY"))screen=Screen::Infinite;

            if(control(65,356,350,"继续游戏",saved.has_value())){current=saved->record;campaign_mode=saved->campaign;game=GameController::restore(saved->snapshot);game.pause(false);camera=CameraController(current.level.dimensions);awarded=game.complete();screen=Screen::Playing;}

            DrawText("空间创造 · 自由挑战 · 算法分析 · 解构报告",65,422,16,ink);

            if(control(65,472,166,"设置"))screen=Screen::Settings;

            if(control(249,472,166,"退出"))break;


        }else if(screen==Screen::Lab){
            if(lab.draw(dt,settings.dark)){screen=lab_return_play?Screen::Playing:Screen::Overview;game.pause(!lab_return_play);notice.clear();}
        }else if(screen==Screen::Chapters){

            for(int i=0;i<5;++i)if(control(80,165.0f+i*62,440,std::to_string(i+1)+"  "+chapters[i],progress.unlocked(i*5))){chapter=i;screen=Screen::Levels;}

            if(control(80,500,200,"返回"))screen=Screen::Main;

        }else if(screen==Screen::Levels){

            DrawText(chapters[chapter],80,145,24,ink);

            for(int i=0;i<5;++i){int index=chapter*5+i;std::string label="关卡 "+std::to_string(index+1)+"   星级 "+std::to_string(progress.stars[index]);

                if(control(80,190.0f+i*60,450,label,progress.unlocked(index))){begin(campaign[index],true);save();}}

            if(control(80,520,200,"章节选择"))screen=Screen::Chapters;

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

                if(CheckCollisionPointRec(GetMousePosition(),box)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))focus=i;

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
            DrawText("外观与交互",80,155,18,theme.muted);DrawText("声音",590,178,24,ink);
            volume_slider({590,230,float(width-660),50},"背景音乐",settings.music_volume);
            volume_slider({590,330,float(width-660),50},"操作音效",settings.sound_volume);
            if(control(590,430,220,"试听音效"))audio.play(Cue::Unlock);
            DrawText(!audio.ready()?"音频设备不可用，当前静音":audio.piano_loaded()?"钢琴背景音乐 · 柔和提示音":"背景音乐加载失败；提示音仍可使用",590,485,18,theme.muted);
            DrawText("Gymnopedie No. 1 · Kevin MacLeod",590,515,16,theme.muted);
            DrawText("incompetech.com · CC BY 4.0",590,540,16,theme.muted);
            if(control(590,575,290,"音乐来源与授权"))OpenURL("https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1100787");
            DrawText("两个音量独立保存；拖动滑块可实时试听。",590,535,16,theme.muted);


            if(control(80,180,350,settings.dark?"主题：深色":"主题：浅色"))settings.dark=!settings.dark;

            if(control(80,240,350,settings.xray?"默认透视：开":"默认透视：关")){settings.xray=!settings.xray;xray=settings.xray;}

            if(control(80,300,350,"动画速度："+std::to_string(settings.animation_speed))){settings.animation_speed=settings.animation_speed>=2?0.5f:settings.animation_speed+0.5f;}

            if(control(80,360,350,"窗口："+std::to_string(settings.width)+" x "+std::to_string(settings.height))){if(settings.width==1280){settings.width=1600;settings.height=900;}else{settings.width=1280;settings.height=800;}SetWindowSize(settings.width,settings.height);}

            if(control(80,440,350,"保存设置并返回")){try{store.save_settings(settings);screen=Screen::Main;}catch(const std::exception& e){notice=e.what();}}

        }else if(screen==Screen::Playing){

            DrawText((campaign_mode?std::string(chapters[current.chapter])+" · 关卡 "+std::to_string(current.number):"解构实验室 · 种子 "+std::to_string(current.seed)).c_str(),30,65,20,ink);

            if(control(width-245.0f,48,215,"暂停 / Esc")){game.pause(true);screen=Screen::Paused;save();}
            const auto resources="反向 "+std::to_string(game.state().reverse_remaining())+"  提示 "+std::to_string(game.state().hint_remaining())+"  撤销 "+std::to_string(game.state().undo_remaining());

            panel({float(width-285),145,265,float(height-280)});

            DrawText("操作资源",width-250,165,22,ink);

            const char* resource_labels[]={"反向次数","提示次数","撤销次数"};int resource_values[]={game.state().reverse_remaining(),game.state().hint_remaining(),game.state().undo_remaining()};
            for(int i=0;i<3;++i){DrawText(resource_labels[i],width-260,210+i*43,18,theme.muted);DrawText(std::to_string(resource_values[i]).c_str(),width-70,205+i*43,27,ink);}
            DrawLine(width-260,340,width-40,340,theme.border);
            if(hover){const auto& a=*std::find_if(game.state().level().arrows.begin(),game.state().level().arrows.end(),[&](const auto& a){return a.id==hover;});DrawText(("选中箭头 "+std::to_string(hover)).c_str(),width-260,360,20,ink);DrawText(a.reversible?"↔ 允许反向":"固定方向",width-260,398,18,ink);DrawText((a.symbiosis_group?"共生组 "+std::to_string(*a.symbiosis_group):"独立箭头").c_str(),width-260,432,18,ink);std::string keys="钥匙：";for(int key:a.key_ids)keys+=std::to_string(key)+" ";DrawText(a.key_ids.empty()?"无钥匙约束":keys.c_str(),width-260,466,18,ink);}else DrawText("悬停箭头查看属性",width-260,365,18,theme.muted);
            auto removed=std::count_if(game.state().arrows().begin(),game.state().arrows().end(),[](auto a){return a.removed;});float target=float(removed)/std::max(std::size_t(1),game.state().arrows().size());shown_progress+=(target-shown_progress)*(1-std::exp(-10*dt));
            DrawText(("解构进度 "+std::to_string(removed)+" / "+std::to_string(game.state().arrows().size())).c_str(),30,100,16,theme.muted);DrawRectangleRounded({200,108,float(width-520),5},1,6,theme.panel);DrawRectangleRounded({200,108,std::max(1.0f,(width-520)*shown_progress),5},1,6,theme.accent);

            DrawRectangle(0,height-120,width,120,background);

            if(control(25,static_cast<float>(height-110),190,reverse_mode?"反向模式：开":"反向模式：关",!game.busy()&&!job.running()))reverse_mode=!reverse_mode;

            if(control(230,static_cast<float>(height-110),160,"提示 [H]",!game.busy()&&!job.running()&&game.state().hint_remaining()>0)){auto state=game.state();auto rev=game.revision();job.start([state,rev]{JobResult r;r.solve=Solver::solve(state);r.revision=rev;return r;});}

            if(control(405,static_cast<float>(height-110),160,"撤销",!game.busy()&&!job.running()&&game.state().undo_remaining()>0)){game.undo();save();}

            if(control(580,static_cast<float>(height-110),160,"空间透视"))xray=!xray;

            if(control(755,static_cast<float>(height-110),160,"重置")){auto r=current;begin(r,campaign_mode);save();}

            if(!campaign_mode&&control(width-250.0f,590,220,"分析当前剩余空间",!game.busy()&&!job.running()&&!lab.model().busy())){game.pause(true);lab.load(game.state());lab_return_play=true;screen=Screen::Lab;}
            if(control(width-250.0f,540,220,"复制种子"))SetClipboardText(std::to_string(current.seed).c_str());

            DrawText((job.running()?"正在后台求解…":game.message()).c_str(),30,height-55,19,ink);

            DrawText("右键旋转 · 中键平移 · 滚轮缩放 · F 复位 · X 透视 · Tab 选择内部",30,height-28,16,ink);

        }else if(screen==Screen::Paused){

            panel({40,160,530,360});DrawText("已暂停",65,180,28,ink);

            if(control(65,235,440,"继续游戏")){game.pause(false);screen=Screen::Playing;}

            if(control(65,295,440,"重新开始")){auto r=current;begin(r,campaign_mode);save();}

            if(control(65,355,440,"保存并返回菜单"))back();

        }else if(screen==Screen::Complete){

            panel({40,160,650,410});DrawText("空间已解构",65,180,28,ink);

            DrawText(("星级："+std::to_string(game.stars())+" / 3").c_str(),65,225,24,ink);

            for(int i=0;i<3;++i)star({480.0f+i*58,237},19,i<game.stars()&&complete_age>i*0.18f?theme.accent:theme.border);
            const auto stats="反向次数："+std::to_string(game.reverse_used())+" / 目标 "+std::to_string(current.reverse_target)+(current.target_optimal?"（已证明最少次数）":"（挑战目标）");DrawText(stats.c_str(),65,265,18,ink);

            DrawText(("失误 "+std::to_string(game.mistakes())+"  提示 "+std::to_string(game.hints_used())+"  撤销 "+std::to_string(game.undos_used())+"  用时（秒） "+std::to_string(static_cast<int>(game.elapsed()))).c_str(),65,300,18,ink);

            if(control(65,345,400,"重新挑战")){auto r=current;begin(r,campaign_mode);save();}

            if(campaign_mode){if(control(65,405,400,"下一关",current.number<25)){begin(campaign[current.number],true);save();}}
            else if(control(65,405,400,"生成新关卡",!job.running())){auto config=current.config;auto special=current.composite.value_or(CompositeConfig{});if(!current.composite){special.reverse_count=special.lock_count=special.symbiosis_pairs=0;special.restricted_exits=false;}auto seed=std::random_device{}();job.start([config,special,seed]{JobResult r;r.generation=generate_quality(config,seed,special);return r;});screen=Screen::Loading;}

            if(control(65,465,400,"返回菜单"))back();

        }

        if(!notice.empty()&&screen!=Screen::Playing&&screen!=Screen::Main)DrawText(notice.substr(0,110).c_str(),30,height-30,16,ink);

        EndDrawing();++frame;

    }

    if(screen==Screen::Playing||screen==Screen::Paused||screen==Screen::Complete)save();

    job.cancel();ui_feedback={};audio.release();menu_view.release();game_view.release();lab.release();unload_ui_font();CloseWindow();return smoke&&!smoke_ok?1:0;

}

}

