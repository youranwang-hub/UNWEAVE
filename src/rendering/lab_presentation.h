#pragma once
#include "application/algorithm_lab.h"
#include <algorithm>
namespace unweave::view {
inline bool lab_search_supported(const GameState& state){
    return state.level().arrows.size()<=std::min(std::size_t(64),SearchLimits{}.max_arrows);
}
inline std::string lab_search_limit(const GameState& state){
    return "此空间共 "+std::to_string(state.level().arrows.size())+" 根箭头，状态搜索最多支持 "+std::to_string(std::min(std::size_t(64),SearchLimits{}.max_arrows))+" 根（按原始空间规模计算）。可继续查看依赖图或使用拓扑排序；这不代表空间无解。";
}
inline std::string lab_result_summary(const LabAnalysis& analysis,const GameState& source){
    const auto& r=analysis.solve;
    if(analysis.failed)return "分析失败，请重试";
    if(analysis.topology_only&&r.status==SolveStatus::TIMEOUT)return "抽离顺序未通过验证，尚未确定解法";
    if(r.status==SolveStatus::SOLVED)return analysis.topology_only?"无需反向即可解构 · 抽离顺序已验证":"已找到并验证解法";
    if(r.status==SolveStatus::UNSOLVABLE){
        if(!analysis.topology_only)return "当前状态与反向预算内没有解法";
        for(const auto& a:source.level().arrows)
            if(source.reverse_remaining()>0&&a.reversible&&!source.arrow(a.id).removed)
                return "当前方向无法完成全部抽离，可尝试反向后求解";
        return "当前方向无法完成全部抽离";
    }
    if(!r.used_topology&&!lab_search_supported(source))return lab_search_limit(source);
    return "本次计算达到限制，尚未确定解法；不代表空间无解。可查看依赖关系，或调整空间规模后重试。";
}
}
