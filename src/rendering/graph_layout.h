#pragma once
#include "algorithms/topology.h"
#include <algorithm>
#include <functional>
#include <numeric>
#include <queue>

namespace unweave::view {
struct GraphPlacement {int id=0,layer=0,row=0;bool cyclic=false;};
struct GraphLayout {std::vector<GraphPlacement> nodes;int layers=1,rows=1;};
// Split tall layers into lanes. Keep nodes with outgoing edges nearest the next layer.
struct GraphSlots {
    std::vector<int> lane,row,counts;
};
inline GraphSlots graph_slots(const GraphLayout& layout,const DependencyGraph& graph,int capacity) {
    GraphSlots slots;
    capacity=std::max(1,capacity);
    slots.lane.resize(layout.nodes.size());
    slots.row.resize(layout.nodes.size());
    std::vector<std::vector<int>> layers(layout.layers);
    for(int i=0;i<int(layout.nodes.size());++i)layers[layout.nodes[i].layer].push_back(i);
    for(auto& layer:layers){
        std::sort(layer.begin(),layer.end(),[&](int a,int b){
            if(graph.adjacency()[a].empty()!=graph.adjacency()[b].empty())
                return graph.adjacency()[a].empty();
            return layout.nodes[a].row<layout.nodes[b].row;
        });
        int lanes=(int(layer.size())+capacity-1)/capacity;
        int offset=int(slots.counts.size());
        slots.counts.resize(offset+lanes);
        for(int i=0;i<int(layer.size());++i){
            // Fill from the right so the last lane can hold all connected
            // sources when a wide first layer also has many isolated nodes.
            int lane=offset+lanes-1-(int(layer.size())-1-i)/capacity;
            slots.lane[layer[i]]=lane;
            slots.row[layer[i]]=slots.counts[lane]++;
        }
    }
    return slots;
}
inline int representative_id(const DependencyGraph& graph,int member){
    if(!member)return 0;
    for(std::size_t i=0;i<graph.groups().size();++i){
        const auto& group=graph.groups()[i];
        if(std::find(group.begin(),group.end(),member)!=group.end())return graph.ids()[i];
    }
    return 0;
}
// Presentation-only SCC condensation and barycentric ordering. Never used to solve a level.
inline GraphLayout layout_graph(const DependencyGraph& graph){
    const int n=int(graph.ids().size());GraphLayout result;result.nodes.resize(n);
    std::vector<int> index(n,-1),low(n),stack,component(n,-1),sizes;std::vector<bool> on_stack(n);int serial=0;
    std::function<void(int)> visit=[&](int v){index[v]=low[v]=serial++;stack.push_back(v);on_stack[v]=true;
        for(auto w:graph.adjacency()[v]){if(index[w]<0){visit(int(w));low[v]=std::min(low[v],low[w]);}else if(on_stack[w])low[v]=std::min(low[v],index[w]);}
        if(low[v]==index[v]){int size=0,w;do{w=stack.back();stack.pop_back();on_stack[w]=false;component[w]=int(sizes.size());++size;}while(w!=v);sizes.push_back(size);}
    };
    for(int i=0;i<n;++i)if(index[i]<0)visit(i);
    std::vector<std::vector<int>> next(sizes.size());std::vector<int> degree(sizes.size()),depth(sizes.size());
    for(int v=0;v<n;++v)for(auto w:graph.adjacency()[v])if(component[v]!=component[w])next[component[v]].push_back(component[w]);
    for(auto& edges:next){std::sort(edges.begin(),edges.end());edges.erase(std::unique(edges.begin(),edges.end()),edges.end());for(int w:edges)++degree[w];}
    std::queue<int> ready;for(int i=0;i<int(sizes.size());++i)if(!degree[i])ready.push(i);
    while(!ready.empty()){int v=ready.front();ready.pop();for(int w:next[v]){depth[w]=std::max(depth[w],depth[v]+1);if(--degree[w]==0)ready.push(w);}}
    for(int i=0;i<n;++i)result.layers=std::max(result.layers,depth[component[i]]+1);
    std::vector<std::vector<int>> columns(result.layers);std::vector<std::vector<int>> parents(n);std::vector<float> rank(n);
    for(int i=0;i<n;++i){columns[depth[component[i]]].push_back(i);for(auto j:graph.adjacency()[i])parents[j].push_back(i);}
    for(auto& column:columns)for(int i=0;i<int(column.size());++i)rank[column[i]]=float(i);
    for(int pass=0;pass<4;++pass)for(int k=0;k<result.layers;++k){int layer=pass%2?result.layers-1-k:k;auto& column=columns[layer];
        auto barycenter=[&](int v){float sum=0;int count=0;if(pass%2){for(auto w:graph.adjacency()[v])if(depth[component[w]]!=layer){sum+=rank[w];++count;}}else for(int w:parents[v])if(depth[component[w]]!=layer){sum+=rank[w];++count;}return count?sum/count:rank[v];};
        std::stable_sort(column.begin(),column.end(),[&](int a,int b){return barycenter(a)<barycenter(b);});
        for(int i=0;i<int(column.size());++i)rank[column[i]]=float(i);
    }
    for(int layer=0;layer<result.layers;++layer){const auto& col=columns[layer];result.rows=std::max(result.rows,int(col.size()));for(int row=0;row<int(col.size());++row){int i=col[row];bool self=std::find(graph.adjacency()[i].begin(),graph.adjacency()[i].end(),std::size_t(i))!=graph.adjacency()[i].end();result.nodes[i]={graph.ids()[i],layer,row,sizes[component[i]]>1||self};}}
    return result;
}
}
