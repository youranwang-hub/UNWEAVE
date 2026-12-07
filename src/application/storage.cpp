#include "application/storage.h"
#include "json.hpp"
#include <fstream>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
namespace unweave {
using Json=nlohmann::json;
namespace {
Json point(Point3D p){return Json::array({p.x,p.y,p.z});}
Point3D point(const Json& j){if(!j.is_array()||j.size()!=3)throw std::invalid_argument("Invalid coordinate");return {j.at(0).get<int>(),j.at(1).get<int>(),j.at(2).get<int>()};}
Json actions(const std::vector<SolverAction>& list){Json j=Json::array();for(auto a:list)j.push_back({{"kind",static_cast<int>(a.kind)},{"id",a.arrow_id}});return j;}
std::vector<SolverAction> actions(const Json& j){
    if(!j.is_array()||j.size()>10000)throw std::invalid_argument("Invalid action list");
    std::vector<SolverAction> r;for(const auto& a:j){int kind=a.at("kind").get<int>();if(kind<0||kind>1)throw std::invalid_argument("Invalid action kind");r.push_back({static_cast<ActionKind>(kind),a.at("id").get<int>()});}return r;
}
Json level_json(const LevelDefinition& l){
    Json j={{"dimensions",point(l.dimensions)},{"rules",{{"reverse",l.rules.reverse_budget},{"hint",l.rules.hint_budget},{"undo",l.rules.undo_budget},{"restricted",l.rules.restricted_exits}}},{"arrows",Json::array()},{"exits",Json::array()}};
    for(const auto& a:l.arrows){Json path=Json::array();for(auto p:a.path)path.push_back(point(p));
        Json arrow={{"id",a.id},{"path",path},{"reversible",a.reversible},{"reversed",a.initially_reversed},{"keys",a.key_ids}};
        arrow["group"]=a.symbiosis_group?Json(*a.symbiosis_group):Json(nullptr);j["arrows"].push_back(arrow);}
    for(const auto& e:l.exits)j["exits"].push_back({{"cell",point(e.cell)},{"direction",static_cast<int>(e.outward)}});return j;
}
LevelDefinition parse_level(const Json& j){
    LevelDefinition l;l.dimensions=point(j.at("dimensions"));
    if(l.dimensions.x<1||l.dimensions.y<1||l.dimensions.z<1||l.dimensions.x>16||l.dimensions.y>16||l.dimensions.z>16)throw std::invalid_argument("Saved map dimensions out of supported bounds");
    const auto& rules=j.at("rules");l.rules={rules.at("restricted").get<bool>(),rules.at("reverse").get<int>(),rules.at("hint").get<int>(),rules.at("undo").get<int>()};
    for(int b:{l.rules.reverse_budget,l.rules.hint_budget,l.rules.undo_budget})if(b<0||b>10000)throw std::invalid_argument("Invalid resource budget");
    if(j.at("arrows").size()>2048)throw std::invalid_argument("Too many arrows");
    for(const auto& x:j.at("arrows")){ArrowDefinition a;a.id=x.at("id");a.reversible=x.at("reversible");a.initially_reversed=x.at("reversed");a.key_ids=x.at("keys").get<std::vector<int>>();
        if(!x.at("group").is_null())a.symbiosis_group=x.at("group").get<int>();for(const auto& p:x.at("path"))a.path.push_back(point(p));l.arrows.push_back(std::move(a));}
    for(const auto& x:j.at("exits")){int dir=x.at("direction");if(dir<0||dir>5)throw std::invalid_argument("Invalid exit direction");l.exits.push_back({point(x.at("cell")),static_cast<Direction>(dir)});}
    validate_level(l);return l;
}
Json config_json(const GenerationConfig& c){return {{"dimensions",point(c.dimensions)},{"fill",c.target_fill},{"min",c.min_length},{"max",c.max_length},{"turn",c.turn_probability},{"attempts",c.max_attempts},{"walk",c.max_walk_nodes}};}
GenerationConfig parse_config(const Json& j){GenerationConfig c;c.dimensions=point(j.at("dimensions"));c.target_fill=j.at("fill");c.min_length=j.at("min");c.max_length=j.at("max");c.turn_probability=j.at("turn");c.max_attempts=j.at("attempts");c.max_walk_nodes=j.at("walk");return c;}
Json record_json(const LevelRecord& r){
    Json j={{"version",1},{"number",r.number},{"chapter",r.chapter},{"seed",r.seed},{"generator",r.generator_version},{"config",config_json(r.config)},{"level",level_json(r.level)},{"reference",actions(r.reference)},{"reverse_target",r.reverse_target},{"mistake_target",r.mistake_target},{"optimal",r.target_optimal}};
    j["composite"]=nullptr;
    if(r.composite){const auto& c=*r.composite;j["composite"]={{"reverse",c.reverse_count},{"locks",c.lock_count},{"pairs",c.symbiosis_pairs},{"exits",c.restricted_exits},{"budget",c.reverse_budget},{"attempts",c.max_injection_attempts},{"limits",{c.search_limits.max_arrows,c.search_limits.max_nodes,c.search_limits.max_ms}}};}return j;
}
LevelRecord parse_record(const Json& j){
    if(j.at("version")!=1)throw std::invalid_argument("Unsupported level version");
    LevelRecord r;r.number=j.at("number");r.chapter=j.at("chapter");r.seed=j.at("seed");r.generator_version=j.at("generator");r.config=parse_config(j.at("config"));r.level=parse_level(j.at("level"));r.reference=actions(j.at("reference"));r.reverse_target=j.at("reverse_target");r.mistake_target=j.at("mistake_target");r.target_optimal=j.at("optimal");
    if(r.number<0||r.number>25||r.chapter<0||r.chapter>4||r.reverse_target<0||r.mistake_target<0)throw std::invalid_argument("Invalid level metadata");
    if(!j.at("composite").is_null()){const auto& x=j.at("composite");CompositeConfig c;c.reverse_count=x.at("reverse");c.lock_count=x.at("locks");c.symbiosis_pairs=x.at("pairs");c.restricted_exits=x.at("exits");c.reverse_budget=x.at("budget");c.max_injection_attempts=x.at("attempts");c.search_limits={x.at("limits").at(0),x.at("limits").at(1),x.at("limits").at(2)};r.composite=c;}
    if(!replay_solution(GameState(r.level),r.reference))throw std::invalid_argument("Saved reference does not clear map");return r;
}
Json read(const std::filesystem::path& path){
    if(std::filesystem::file_size(path)>4*1024*1024)throw std::invalid_argument("Save file too large");
    std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Cannot open save");return Json::parse(f);
}
void atomic_write(const std::filesystem::path& path,const Json& j){
    std::filesystem::create_directories(path.parent_path());auto temp=path;temp+=".tmp";auto backup=path;backup+=".bak";
    {std::ofstream out(temp,std::ios::binary|std::ios::trunc);out<<j.dump(2);out.flush();if(!out)throw std::runtime_error("Cannot write save");}
    if(std::filesystem::exists(path)) {
        try{(void)read(path);std::filesystem::copy_file(path,backup,std::filesystem::copy_options::overwrite_existing);}
        catch(const Json::exception&){} // Keep the last parseable backup after a corrupt primary.
    }
#ifdef _WIN32
    if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Atomic save replacement failed");
#else
    std::filesystem::rename(temp,path);
#endif
}
template<class F> auto recover(const std::filesystem::path& path,std::string& warning,F parse)->std::optional<decltype(parse(Json{}))>{
    if(!std::filesystem::exists(path))return {};
    try{return parse(read(path));}catch(const std::exception& e){warning=std::string("Save rejected: ")+e.what();}
    auto backup=path;backup+=".bak";
    try{auto value=parse(read(backup));warning="Recovered valid backup: "+path.filename().string();return value;}catch(const std::exception&){}return {};
}
}
bool Progress::unlocked(int i)const{return i>=0&&i<static_cast<int>(stars.size())&&(i==0||stars[i-1]>0);}
void Progress::record(int i,int earned){if(!unlocked(i)||earned<1||earned>3)throw std::invalid_argument("Invalid progress update");stars[i]=std::max(stars[i],earned);}
void SaveStore::save_progress(const Progress& p)const{atomic_write(root_/"progress.json",{{"version",1},{"stars",p.stars}});}
Progress SaveStore::load_progress(std::string& warning)const{
    auto r=recover(root_/"progress.json",warning,[](const Json& j){if(j.at("version")!=1)throw std::invalid_argument("Progress version");Progress p;p.stars=j.at("stars").get<std::vector<int>>();if(p.stars.size()!=25)throw std::invalid_argument("Progress count");bool gap=false;for(int n:p.stars){if(n<0||n>3||(gap&&n>0))throw std::invalid_argument("Invalid progress");if(n==0)gap=true;}return p;});return r.value_or(Progress{});
}
void SaveStore::save_settings(const Settings& s)const{atomic_write(root_/"settings.json",{{"version",1},{"dark",s.dark},{"xray",s.xray},{"width",s.width},{"height",s.height},{"speed",s.animation_speed},{"music_volume",s.music_volume},{"sound_volume",s.sound_volume}});}
Settings SaveStore::load_settings(std::string& warning)const{
    auto r=recover(root_/"settings.json",warning,[](const Json& j){if(j.at("version")!=1)throw std::invalid_argument("Settings version");Settings s;s.dark=j.at("dark");s.xray=j.at("xray");s.width=j.at("width");s.height=j.at("height");s.animation_speed=j.at("speed");s.music_volume=j.value("music_volume",0.35f);s.sound_volume=j.value("sound_volume",0.65f);if(s.width<960||s.width>3840||s.height<600||s.height>2160||!std::isfinite(s.animation_speed)||s.animation_speed<0.25f||s.animation_speed>3||!std::isfinite(s.music_volume)||!std::isfinite(s.sound_volume)||s.music_volume<0||s.music_volume>1||s.sound_volume<0||s.sound_volume>1)throw std::invalid_argument("Settings range");return s;});return r.value_or(Settings{});
}
void SaveStore::save_session(const LevelRecord& record,const GameController& game,bool campaign)const{
    const auto s=game.snapshot();Json states=Json::array();for(auto a:s.expected_states)states.push_back({a.removed,a.reversed});
    atomic_write(root_/"session.json",{{"version",1},{"record",record_json(record)},{"campaign",campaign},{"actions",actions(s.actions)},{"state",states},{"mistakes",s.mistakes},{"hints",s.hints_used},{"undos",s.undos_used},{"elapsed",s.elapsed},{"paused",s.paused}});
}
std::optional<SavedSession> SaveStore::load_session(std::string& warning)const{
    return recover(root_/"session.json",warning,[](const Json& j){if(j.at("version")!=1)throw std::invalid_argument("Session version");SavedSession saved;saved.record=parse_record(j.at("record"));saved.campaign=j.at("campaign");auto& s=saved.snapshot;s.level=saved.record.level;s.actions=actions(j.at("actions"));s.mistakes=j.at("mistakes");s.hints_used=j.at("hints");s.undos_used=j.at("undos");s.elapsed=j.at("elapsed");s.paused=j.at("paused");s.reverse_target=saved.record.reverse_target;s.mistake_target=saved.record.mistake_target;
        for(const auto& state:j.at("state"))s.expected_states.push_back({state.at(0).get<bool>(),state.at(1).get<bool>()});
        (void)GameController::restore(s);return saved;});
}
void SaveStore::write_level(const std::filesystem::path& path,const LevelRecord& r){atomic_write(path,record_json(r));}
LevelRecord SaveStore::read_level(const std::filesystem::path& path){return parse_record(read(path));}
std::vector<LevelRecord> load_campaign(const std::filesystem::path& directory){
    std::vector<LevelRecord> result;for(int i=1;i<=25;++i){auto r=SaveStore::read_level(directory/(std::to_string(i)+".json"));if(r.number!=i||r.chapter!=(i-1)/5)throw std::invalid_argument("Campaign numbering mismatch");result.push_back(std::move(r));}return result;
}
void export_campaign(const std::filesystem::path& directory){
    for(int i=0;i<25;++i){
        LevelRecord r;r.number=i+1;r.chapter=i/5;GenerationConfig c;c.dimensions=r.chapter==0?Point3D{3,3,3}:Point3D{4,4,4};c.target_fill=r.chapter==0?0.25:0.3;c.max_length=4;r.config=c;
        bool accepted=false;
        for(std::uint32_t seed=1000+i*100;seed<1100+static_cast<std::uint32_t>(i*100);++seed){
            GenerationResult gen;
            if(r.chapter<2)gen=LevelGenerator::generate(c,seed);
            else {CompositeConfig special;special.reverse_count=r.chapter==3?0:1;special.lock_count=r.chapter>=3?1:0;special.symbiosis_pairs=r.chapter>=3?1:0;special.restricted_exits=r.chapter==4;special.reverse_budget=3;r.composite=special;gen=LevelGenerator::generate_composite(c,seed,special);}
            if(gen.status!=GenerationStatus::Success)continue;
            if(r.chapter==2 && (!gen.minimum_reversals || *gen.minimum_reversals==0))continue;
            r.level=*gen.level;r.level.rules.hint_budget=3;r.level.rules.undo_budget=5;
            r.seed=seed;r.generator_version=gen.generator_version;r.reference=gen.reference_actions;
            r.target_optimal=gen.optimality_proven;r.reverse_target=gen.minimum_reversals.value_or(static_cast<int>(std::count_if(r.reference.begin(),r.reference.end(),[](auto a){return a.kind==ActionKind::Reverse;})));
            if(!replay_solution(GameState(r.level),r.reference))continue;
            accepted=true;break;
        }
        if(!accepted)throw std::runtime_error("Could not find validated campaign candidate");
        SaveStore::write_level(directory/(std::to_string(i+1)+".json"),r);
    }
}
}
