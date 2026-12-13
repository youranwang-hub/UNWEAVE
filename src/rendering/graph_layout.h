#pragma once
#include "algorithms/topology.h"
#include <algorithm>
#include <functional>
#include <numeric>
#include <queue>

namespace unweave::view {
struct GraphPlacement {int id=0,layer=0,row=0;bool cyclic=false;};
struct GraphLayout {std::vector<GraphPlacement> nodes;int layers=1,rows=1;};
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
