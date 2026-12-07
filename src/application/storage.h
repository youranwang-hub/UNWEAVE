#pragma once
#include "application/game_controller.h"
#include "algorithms/generator.h"
#include <filesystem>
namespace unweave {
struct LevelRecord {
    int number=0,chapter=0;
    std::uint32_t seed=0;
    std::string generator_version;
    GenerationConfig config;
    std::optional<CompositeConfig> composite;
    LevelDefinition level;
    std::vector<SolverAction> reference;
    int reverse_target=0,mistake_target=0;
    bool target_optimal=false;
};
struct Settings {
    bool dark=false,xray=false;
    int width=1280,height=800;
    float animation_speed=1;
    float music_volume=0.35f,sound_volume=0.65f;
};
struct Progress {
    std::vector<int> stars=std::vector<int>(25,0);
    bool unlocked(int index) const;
    void record(int index,int earned);
};
struct SavedSession {LevelRecord record;ControllerSnapshot snapshot;bool campaign=false;};
class SaveStore {
public:
    explicit SaveStore(std::filesystem::path root):root_(std::move(root)){}
    void save_progress(const Progress& progress) const;
    Progress load_progress(std::string& warning) const;
    void save_settings(const Settings& settings) const;
    Settings load_settings(std::string& warning) const;
    void save_session(const LevelRecord& record,const GameController& game,bool campaign) const;
    std::optional<SavedSession> load_session(std::string& warning) const;
    static void write_level(const std::filesystem::path& path,const LevelRecord& record);
    static LevelRecord read_level(const std::filesystem::path& path);
private:std::filesystem::path root_;
};
std::vector<LevelRecord> load_campaign(const std::filesystem::path& directory);
void export_campaign(const std::filesystem::path& directory);
}
