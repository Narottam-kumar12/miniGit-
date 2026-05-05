
#include "commit_graph.h"
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <cstdint>

void IndexedCommitGraph::insert(const Commit& commit) {
    index_[commit.hash] = CommitNode{commit, commit.parentHash};
}

std::optional<CommitNode>
IndexedCommitGraph::lookup(const std::string& hash) const {
    auto it=index_.find(hash);
    if(it==index_.end()) return std::nullopt;
    return it->second;
}

std::vector<Commit>
IndexedCommitGraph::getHistory(const std::string& startHash) const {
    std::vector<Commit> h; std::string cur=startHash;
    while(!cur.empty()){
        auto node=lookup(cur); if(!node) break;
        h.push_back(node->commit); cur=node->parentHash;
    }
    return h;
}

std::string IndexedCommitGraph::findLCA(const std::string& a,
                                         const std::string& b) const {
    std::unordered_set<std::string> anc;
    std::string cur=a;
    while(!cur.empty()){
        anc.insert(cur);
        auto n=lookup(cur); if(!n) break; cur=n->parentHash;
    }
    cur=b;
    while(!cur.empty()){
        if(anc.count(cur)) return cur;
        auto n=lookup(cur); if(!n) break; cur=n->parentHash;
    }
    return "";
}

void IndexedCommitGraph::save(const std::string& path) const {
    std::ofstream f(path,std::ios::binary);
    if(!f) return;
    for(auto& [h,node]:index_){
        std::string data=node.commit.serialize();
        uint32_t len=(uint32_t)data.size();
        f.write(reinterpret_cast<const char*>(&len),4);
        f.write(data.c_str(),len);
    }
}

void IndexedCommitGraph::load(const std::string& path) {
    std::ifstream f(path,std::ios::binary);
    if(!f) return;
    index_.clear();
    while(f.peek()!=EOF){
        uint32_t len=0;
        f.read(reinterpret_cast<char*>(&len),4);
        if(f.fail()) break;
        std::string data(len,'\0');
        f.read(data.data(),len);
        if(f.fail()) break;
        Commit c=Commit::deserialize(data);
        index_[c.hash]={c,c.parentHash};
    }
}
