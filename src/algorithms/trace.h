#pragma once
#include "core/model.h"
#include <cstdint>
#include <vector>
namespace unweave {
enum class TraceKind { TopologyReady, TopologyPop, SearchPop, SearchRelax, GenerationAttempt, GenerationAccepted };
struct TraceNode {std::uint64_t removed=0,reversed=0;int cost=0;};
struct AlgorithmEvent {
 TraceKind kind=TraceKind::TopologyReady;int arrow_id=0,action=0,cost=0;
 std::size_t visited=0,queue_size=0,attempt=0;TraceNode state;
 std::vector<TraceNode> queue;std::vector<int> ready,node_ids;std::vector<std::size_t> indegrees;
 std::vector<ArrowDefinition> generated;
};
struct AlgorithmTrace {
 std::vector<AlgorithmEvent> events;std::size_t max_events=2048,max_queue=32;bool truncated=false;
 bool accepting() {if(events.size()<max_events)return true;truncated=true;return false;}
 void append(AlgorithmEvent event){events.push_back(std::move(event));}
};
inline thread_local AlgorithmTrace* active_trace=nullptr;
class TraceScope {
 AlgorithmTrace* previous_;
public:explicit TraceScope(AlgorithmTrace& trace):previous_(active_trace){active_trace=&trace;}
 ~TraceScope(){active_trace=previous_;}
 TraceScope(const TraceScope&)=delete;TraceScope& operator=(const TraceScope&)=delete;
};
}
