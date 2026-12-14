#pragma once

#include "application/game_controller.h"

#include "raylib.h"
#include "rendering/visual_style.h"
#include <memory>



namespace unweave::view {

constexpr float pipe_radius=VisualStyle::radius;

Vector3 world(Point3D p);

std::vector<Vector3> animated_path(const std::vector<std::deque<Point3D>>& frames,float position);

class CameraController {

public:

    explicit CameraController(Point3D dimensions);

    void reset();

    void orbit(Vector2 delta);

    void pan(Vector2 delta);

    void zoom(float wheel);

    void update(bool enabled=true);

    const Camera3D& camera() const { return camera_; }

private:

    Camera3D camera_{};

    Vector3 center_{};

    Vector2 previous_mouse_{}; bool tracking_=false;

    float zoom_goal_=0;

    float yaw_=0,pitch_=0,distance_=0,home_distance_=0;

    void refresh();

};

class MousePicker {

public:

    static std::vector<int> hits(Ray ray,const GameState& state);

};

class ArrowRenderer {

public:

    static void draw(const std::vector<Vector3>& path,Color color,bool highlighted,float expansion=0);

};

struct SceneEffects;
class SceneRenderer {
    inline static Shader sculpture{};
    inline static int eye_loc=-1,key_loc=-1,lighting_loc=-1,soft_loc=-1;
    mutable std::shared_ptr<SceneEffects> effects_;

public:

    static void release_shader();
    void draw(const GameController& game,const Camera3D& camera,int hover,bool xray,bool dark=false,bool labels=true) const;

};

int run_prototype(int argc,char** argv);

int run_game(int argc,char** argv);

}

