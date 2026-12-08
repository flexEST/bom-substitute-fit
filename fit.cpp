#include <algorithm>
#include <charconv>
#include <fstream>
#include <iostream>
#include <map>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using Qty = long long;
constexpr Qty qty_limit = 1000000;
constexpr Qty infinity = 1000000000000LL;

struct Edge { int to, rev; Qty cap; };
struct Flow {
    std::vector<std::vector<Edge>> graph;
    std::vector<int> level;
    std::vector<std::size_t> next;
    explicit Flow(int n) : graph(n), level(n), next(n) {}
    std::size_t add(int from, int to, Qty capacity) {
        auto idx = graph[from].size();
        graph[from].push_back({to, static_cast<int>(graph[to].size()),capacity});
        graph[to].push_back({from,static_cast<int>(idx),0});
        return idx;
    }
    bool levels(int source, int sink) {
        std::fill(level.begin(),level.end(),-1);
        std::queue<int> q;
        q.push(source);
        level[source]=0;
        while (!q.empty()) {
            int u=q.front();
            q.pop();
            for (const auto& e : graph[u])
                if (e.cap && level[e.to]<0) {
                    level[e.to]=level[u]+1;
                    q.push(e.to);
                }
        }
        return level[sink]>=0;
    }
    Qty push(int u, int sink, Qty want) {
        if (u==sink) return want;
        for (auto& i=next[u];i<graph[u].size();++i) {
            auto& e=graph[u][i];
            if (!e.cap || level[e.to]!=level[u]+1) continue;
            Qty sent=push(e.to,sink,std::min(want,e.cap));
            if (!sent) continue;
            e.cap-=sent;
            graph[e.to][e.rev].cap+=sent;
            return sent;
        }
        return 0;
    }
    Qty max_flow(int source,int sink) {
        Qty total=0;
        while (levels(source,sink)) {
            std::fill(next.begin(),next.end(),0);
            while (Qty sent=push(source,sink,infinity)) total+=sent;
        }
        return total;
    }
};

Qty parse_qty(const std::string& s, Qty minimum) {
    Qty v=0;
    const auto result=std::from_chars(s.data(),s.data()+s.size(),v);
    if (result.ec!=std::errc{} || result.ptr!=s.data()+s.size() ||
        v<minimum || v>qty_limit)
        throw std::runtime_error("quantity outside allowed integer range");
    return v;
}
bool valid_id(const std::string& s) {
    return !s.empty() && s.size()<=60 &&
        s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == std::string::npos;
}
struct Input {
    std::map<std::string,Qty> needs, stock;
    std::map<std::pair<std::string,std::string>,std::size_t> approvals;
};
Input read(std::istream& in) {
    Input data;
    std::string line;
    std::size_t number=0;
    while (std::getline(in,line)) {
        ++number;
        try {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (number>20000 || line.size()>512) throw std::runtime_error("input size limit exceeded");
            if (line.empty() || line[0]=='#') continue;
            std::istringstream row(line);
            std::string op,a,b,extra;
            if (!(row>>op>>a>>b) || row>>extra || !valid_id(a))
                throw std::runtime_error("expected operation and two fields");
            if (op=="need" || op=="stock") {
                auto& table=op=="need"?data.needs:data.stock;
                if (!table.emplace(a,parse_qty(b,op=="need"?1:0)).second)
                    throw std::runtime_error("duplicate requirement or stock identifier");
                if (table.size()>400) throw std::runtime_error("more than 400 identifiers of one kind");
            } else if (op=="allow") {
                if (!valid_id(b)) throw std::runtime_error("invalid stock identifier");
                if (!data.approvals.emplace(std::make_pair(a,b),number).second)
                    throw std::runtime_error("duplicate approval");
            } else throw std::runtime_error("unknown operation");
        } catch (const std::runtime_error& e) {
            throw std::runtime_error("line "+std::to_string(number)+": "+e.what());
        }
    }
    if (in.bad() || !in.eof()) throw std::runtime_error("input read failed");
    if (data.needs.empty()) throw std::runtime_error("no requirements");
    for (const auto& [pair,line_no] : data.approvals)
        if (!data.needs.count(pair.first) || !data.stock.count(pair.second))
            throw std::runtime_error("line "+std::to_string(line_no)+": approval references an unknown identifier");
    return data;
}

int audit(const Input& data, Qty batch) {
    std::map<std::string,int> req_id,sku_id;
    int node=1;
    for (const auto& entry : data.needs) req_id.emplace(entry.first,node++);
    for (const auto& entry : data.stock) sku_id.emplace(entry.first,node++);
    int sink=node;
    Flow f(sink+1);
    std::map<std::string,std::size_t> demand_arc, stock_arc;
    std::map<std::pair<std::string,std::string>,std::size_t> allocations;
    Qty total_need=0;
    for (const auto& [name,n] : data.needs) {
        demand_arc[name]=f.add(0,req_id.at(name),n*batch);
        total_need+=n*batch;
    }
    for (const auto& [name,n] : data.stock)
        stock_arc[name]=f.add(sku_id.at(name),sink,n);
    for (const auto& [pair,line_no] : data.approvals) {
        (void)line_no;
        allocations[pair]=f.add(req_id.at(pair.first),sku_id.at(pair.second),infinity);
    }
    Qty assigned=f.max_flow(0,sink);
    std::cout<<"summary\t"<<batch<<'\t'<<total_need<<'\t'<<assigned<<'\n';
    for (const auto& [pair,index] : allocations) {
        Qty used=infinity-f.graph[req_id.at(pair.first)][index].cap;
        if (used) std::cout<<"allocate\t"<<pair.first<<'\t'<<pair.second<<'\t'<<used<<'\n';
    }
    for (const auto& [name,index] : demand_arc) {
        Qty remaining=f.graph[0][index].cap;
        if (remaining) std::cout<<"short\t"<<name<<'\t'<<remaining<<'\n';
    }
    if (assigned!=total_need) {
        // max_flow's final level search gives the residual min-cut partition.
        Qty competing=0,available=0;
        for (const auto& [name,id] : req_id)
            if (f.level[id]>=0) {
                Qty demand=data.needs.at(name)*batch;
                competing+=demand;
                std::cout<<"bottleneck_need\t"<<name<<'\t'<<demand<<'\n';
            }
        for (const auto& [name,id] : sku_id)
            if (f.level[id]>=0) {
                available+=data.stock.at(name);
                std::cout<<"bottleneck_stock\t"<<name<<'\t'<<data.stock.at(name)<<'\n';
            }
        std::cout<<"bottleneck_total\t"<<competing<<'\t'<<available<<'\n';
    }
    for (const auto& [name,index] : stock_arc)
        std::cout<<"unused\t"<<name<<'\t'<<f.graph[sku_id.at(name)][index].cap<<'\n';
    return assigned==total_need?0:1;
}

int main(int argc, char** argv) {
    try {
        if (argc!=3) throw std::runtime_error("usage: bom-substitute-fit PLAN BATCH_SIZE");
        auto batch=parse_qty(argv[2],1);
        std::ifstream in(argv[1]);
        if (!in) throw std::runtime_error("cannot open plan");
        return audit(read(in),batch);
    } catch (const std::exception& e) {
        std::cerr<<"bom-substitute-fit: "<<e.what()<<'\n';
        return 2;
    }
}
