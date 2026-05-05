
#include "merkle_tree.h"
#include "sha256.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <filesystem>
namespace fs=std::filesystem;

void CachedMerkleTree::addFile(const std::string& path,
                                const std::string& content) {
    std::string nh=SHA256::hash("blob\n"+content);
    auto it=nodes_.find(path);
    if(it!=nodes_.end()){
        if(it->second->hash==nh) return; // Same content -- skip!
        it->second->hash=nh; it->second->dirty=true;
    } else {
        auto node=std::make_shared<MerkleNode>();
        node->path=path; node->hash=nh;
        node->isLeaf=true; node->dirty=true; node->mtime=0;
        nodes_[path]=node;
    }
    rootDirty_=true; markDirtyPath(path);
}

void CachedMerkleTree::removeFile(const std::string& path) {
    nodes_.erase(path); rootDirty_=true;
}

std::string CachedMerkleTree::computeRoot() {
    if(!rootDirty_) return cachedRoot_; // Cached!
    std::vector<std::string> ps;
    for(auto& [p,_]:nodes_) ps.push_back(p);
    std::sort(ps.begin(),ps.end());
    std::ostringstream oss;
    for(auto& p:ps) oss<<p<<":"<<nodes_[p]->hash<<"\n";
    cachedRoot_=SHA256::hash(oss.str()); rootDirty_=false;
    for(auto& [p,node]:nodes_) node->dirty=false;
    return cachedRoot_;
}

std::string CachedMerkleTree::getFileHash(const std::string& path) const {
    auto it=nodes_.find(path);
    return (it==nodes_.end())?"":it->second->hash;
}

bool CachedMerkleTree::subtreesEqual(const std::string& a,
                                      const std::string& b) const {
    auto ia=nodes_.find(a), ib=nodes_.find(b);
    if(ia==nodes_.end()||ib==nodes_.end()) return false;
    return ia->second->hash==ib->second->hash;
}

std::vector<std::string> CachedMerkleTree::getDirtyFiles() const {
    std::vector<std::string> d;
    for(auto& [p,n]:nodes_) if(n->dirty) d.push_back(p);
    return d;
}

std::vector<std::string> CachedMerkleTree::getAllFiles() const {
    std::vector<std::string> f;
    for(auto& [p,_]:nodes_) f.push_back(p);
    std::sort(f.begin(),f.end()); return f;
}

void CachedMerkleTree::markAllClean() {
    for(auto& [p,n]:nodes_) n->dirty=false; rootDirty_=false;
}

void CachedMerkleTree::markDirtyPath(const std::string& path) {
    std::string p=path;
    while(true){
        size_t sl=p.rfind('/'); if(sl==std::string::npos) break;
        p=p.substr(0,sl);
        auto it=nodes_.find(p); if(it!=nodes_.end()) it->second->dirty=true;
    }
}

void CachedMerkleTree::save(const std::string& cp) const {
    std::ofstream f(cp); if(!f) return;
    for(auto& [path,node]:nodes_)
        f<<path<<"|"<<node->hash<<"|"<<(node->dirty?"1":"0")<<"|"<<node->mtime<<"\n";
    f<<"ROOT|"<<cachedRoot_<<"\n";
}

void CachedMerkleTree::load(const std::string& cp) {
    std::ifstream f(cp); if(!f) return;
    nodes_.clear(); std::string line;
    while(std::getline(f,line)){
        if(line.empty()) continue;
        std::istringstream iss(line);
        std::string path,hash,ds,ms;
        std::getline(iss,path,'|'); std::getline(iss,hash,'|');
        std::getline(iss,ds,'|');   std::getline(iss,ms,'|');
        if(path=="ROOT"){cachedRoot_=hash;rootDirty_=false;continue;}
        auto node=std::make_shared<MerkleNode>();
        node->path=path; node->hash=hash; node->dirty=(ds=="1");
        node->isLeaf=true;
        try{node->mtime=std::stoll(ms);}catch(...){node->mtime=0;}
        nodes_[path]=node;
    }
}

void CachedMerkleTree::print() const {
    std::vector<std::string> ps;
    for(auto& [p,_]:nodes_) ps.push_back(p);
    std::sort(ps.begin(),ps.end());
    for(auto& p:ps){
        auto& n=nodes_.at(p);
        std::cout<<(n->dirty?"[DIRTY] ":"[CLEAN] ")
                 <<p<<"  "<<n->hash.substr(0,8)<<"...\n";
    }
}
