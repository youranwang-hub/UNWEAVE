#pragma once
#include "application/storage.h"
#include <algorithm>

namespace unweave {
// Adapted from teammate LevelEditorModel: arrow paths and existing rules only.
class ArrowEditor {
    LevelDefinition level_;
    std::vector<Point3D> draft_;
    int next_=1;
public:
    ArrowEditor(){level_.dimensions={5,5,5};level_.rules={false,3,3,5};}
    const LevelDefinition& level()const{return level_;}
    const std::vector<Point3D>& draft()const{return draft_;}
    bool can_place(Point3D p)const{
        SpatialGrid grid(level_.dimensions);
        if(!grid.contains(p))return false;
        for(const auto& a:level_.arrows)if(std::find(a.path.begin(),a.path.end(),p)!=a.path.end())return false;
        if(std::find(draft_.begin(),draft_.end(),p)!=draft_.end())return false;
        if(!draft_.empty()){auto q=draft_.back();if(std::abs(p.x-q.x)+std::abs(p.y-q.y)+std::abs(p.z-q.z)!=1)return false;}
        return true;
    }
    bool click(Point3D p){if(!can_place(p))return false;draft_.push_back(p);return true;
    }
    bool finish(){if(draft_.size()<2)return false;ArrowDefinition a;a.id=next_++;a.path=draft_;level_.arrows.push_back(a);draft_.clear();return true;}
    bool undo(){if(!draft_.empty()){draft_.pop_back();return true;}if(level_.arrows.empty())return false;level_.arrows.pop_back();return true;}
    bool erase(Point3D p){auto& a=level_.arrows;auto it=std::find_if(a.begin(),a.end(),[&](const auto& x){return std::find(x.path.begin(),x.path.end(),p)!=x.path.end();});if(it==a.end())return false;a.erase(it);return true;}
    void clear(){level_.arrows.clear();draft_.clear();next_=1;}
    void load(LevelDefinition l){validate_level(l);level_=std::move(l);draft_.clear();next_=1;for(const auto& a:level_.arrows)next_=std::max(next_,a.id+1);}
    void resize(Point3D d){if(d.x<2||d.y<2||d.z<2||d.x>8||d.y>8||d.z>8)throw std::invalid_argument("Editor size");clear();level_.dimensions=d;}
    LevelDefinition preview()const{auto l=level_;if(draft_.size()>1){ArrowDefinition a;a.id=next_;a.path=draft_;l.arrows.push_back(a);}return l;}
};
}
