
#include "objects.h"
#include "sha256.h"
#include <sstream>
#include <chrono>
#include <ctime>

Blob Blob::create(const std::string& content) {
    Blob b; b.content=content;
    b.hash=SHA256::hash("blob\n"+content);
    return b;
}
std::string Blob::serialize() const { return "blob\n"+content; }
Blob Blob::deserialize(const std::string& data) {
    Blob b;
    size_t nl=data.find('\n');
    b.content=data.substr(nl+1);
    b.hash=SHA256::hash(data);
    return b;
}

Tree Tree::create(const std::vector<TreeEntry>& entries) {
    Tree t; t.entries=entries;
    std::ostringstream oss; oss<<"tree\n";
    for(auto& e:entries) oss<<e.mode<<" "<<e.name<<" "<<e.hash<<"\n";
    t.hash=SHA256::hash(oss.str());
    return t;
}
std::string Tree::serialize() const {
    std::ostringstream oss; oss<<"tree\n";
    for(auto& e:entries) oss<<e.mode<<" "<<e.name<<" "<<e.hash<<"\n";
    return oss.str();
}
Tree Tree::deserialize(const std::string& data) {
    Tree t; std::istringstream iss(data); std::string line;
    std::getline(iss,line);
    while(std::getline(iss,line)){
        if(line.empty()) continue;
        std::istringstream ls(line); TreeEntry e;
        ls>>e.mode>>e.name>>e.hash; t.entries.push_back(e);
    }
    t.hash=SHA256::hash(data); return t;
}

Commit Commit::create(const std::string& treeHash,
                      const std::string& parentHash,
                      const std::string& author,
                      const std::string& message) {
    Commit c; c.treeHash=treeHash; c.parentHash=parentHash;
    c.author=author; c.message=message;
    auto now=std::chrono::system_clock::now();
    std::time_t t=std::chrono::system_clock::to_time_t(now);
    char buf[32]; std::strftime(buf,sizeof(buf),"%Y-%m-%d %H:%M:%S",std::localtime(&t));
    c.timestamp=buf; c.hash=SHA256::hash(c.serialize());
    return c;
}
std::string Commit::serialize() const {
    std::ostringstream oss;
    oss<<"commit\ntree "<<treeHash<<"\nparent "<<parentHash
       <<"\nauthor "<<author<<"\ntimestamp "<<timestamp
       <<"\nmessage "<<message<<"\n";
    return oss.str();
}
Commit Commit::deserialize(const std::string& data) {
    Commit c; std::istringstream iss(data); std::string line;
    std::getline(iss,line);
    while(std::getline(iss,line)){
        if(line.empty()) continue;
        size_t sp=line.find(' ');
        std::string k=line.substr(0,sp), v=line.substr(sp+1);
        if(k=="tree") c.treeHash=v;
        else if(k=="parent") c.parentHash=v;
        else if(k=="author") c.author=v;
        else if(k=="timestamp") c.timestamp=v;
        else if(k=="message") c.message=v;
    }
    c.hash=SHA256::hash(data); return c;
}
