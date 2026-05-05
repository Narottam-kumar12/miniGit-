
#include "repository.h"
#include "sha256.h"
#include <fstream>
#include <sstream>
#include <iostream>

Repository::Repository(const std::string& workDir)
    : workDir_(fs::absolute(workDir).string())
    , repoDir_(workDir_+"/.minigit")
{
    if(isRepo()){
        commitGraph_.load(commitIdxFile());
        merkleTree_.load(merkleCacheFile());
        loadIndex();
    }
}

bool Repository::init(){
    if(isRepo()){std::cout<<"Pehle se repo hai.\n";return false;}
    fs::create_directories(objectsDir());
    fs::create_directories(refsDir());
    writeHEAD("ref: refs/heads/main");
    std::ofstream(indexFile()).close();
    std::cout<<"Initialized MiniGit++ repo in "<<repoDir_<<"\n";
    return true;
}

bool Repository::add(const std::string& filepath){
    fs::path full=fs::path(workDir_)/filepath;
    if(!fs::exists(full)){std::cerr<<"fatal: '"<<filepath<<"' nahi mila\n";return false;}
    std::ifstream f(full); std::ostringstream ss; ss<<f.rdbuf();
    std::string content=ss.str();
    Blob blob=Blob::create(content);
    writeObject(blob.hash,blob.serialize());
    stagingArea_[filepath]={filepath,blob.hash,content};
    merkleTree_.addFile(filepath,content);
    saveIndex();
    std::cout<<"[staged] "<<filepath<<" ("<<blob.hash.substr(0,8)<<"...)\n";
    return true;
}

std::string Repository::commit(const std::string& msg,const std::string& author){
    if(stagingArea_.empty()){std::cout<<"Nothing to commit\n";return "";}
    Tree tree=buildTree(); writeObject(tree.hash,tree.serialize());
    std::string mroot=merkleTree_.computeRoot();
    std::string parent=headHash();
    Commit c=Commit::create(tree.hash,parent,author,msg);
    writeObject(c.hash,c.serialize());
    commitGraph_.insert(c); commitGraph_.save(commitIdxFile());
    merkleTree_.markAllClean(); merkleTree_.save(merkleCacheFile());
    std::string head=readHEAD();
    if(head.rfind("ref: refs/heads/",0)==0) setRef(head.substr(16),c.hash);
    else writeHEAD(c.hash);
    stagingArea_.clear(); saveIndex();
    std::cout<<"["<<currentBranch()<<" "<<c.hash.substr(0,7)<<"] "<<msg<<"\n";
    std::cout<<"Merkle root: "<<mroot.substr(0,16)<<"...\n";
    return c.hash;
}

void Repository::log(int limit) const {
    std::string start=headHash();
    if(start.empty()){std::cout<<"Koi commit nahi.\n";return;}
    auto history=commitGraph_.getHistory(start);
    int count=0;
    for(auto& c:history){
        if(limit>0&&count++>=limit) break;
        std::cout<<"\033[33mcommit "<<c.hash<<"\033[0m\n"
                 <<"Author:    "<<c.author<<"\n"
                 <<"Date:      "<<c.timestamp<<"\n"
                 <<"\n    "<<c.message<<"\n\n";
    }
}

void Repository::status() const {
    std::cout<<"On branch "<<currentBranch()<<"\n\n";
    if(!stagingArea_.empty()){
        std::cout<<"Changes staged:\n";
        for(auto& [p,_]:stagingArea_)
            std::cout<<"\033[32m\tnew file: "<<p<<"\033[0m\n";
        std::cout<<"\n";
    }
    auto dirty=merkleTree_.getDirtyFiles();
    if(!dirty.empty()){
        std::cout<<"Modified files:\n";
        for(auto& p:dirty) std::cout<<"\033[31m\tmodified: "<<p<<"\033[0m\n";
        std::cout<<"\n";
    }
    if(stagingArea_.empty()&&dirty.empty())
        std::cout<<"nothing to commit, working tree clean\n";
}

bool Repository::branch(const std::string& name){
    setRef(name,headHash());
    std::cout<<"Branch '"<<name<<"' created.\n";
    return true;
}

bool Repository::checkout(const std::string& target){
    if(fs::exists(refsDir()+"/"+target)){
        writeHEAD("ref: refs/heads/"+target);
        std::cout<<"Switched to branch '"<<target<<"'\n";
    } else if(commitGraph_.contains(target)){
        writeHEAD(target);
        std::cout<<"HEAD detached at "<<target.substr(0,7)<<"\n";
    } else {
        std::cerr<<"error: '"<<target<<"' nahi mila\n";return false;
    }
    return true;
}

void Repository::listBranches() const {
    std::string cur=currentBranch();
    if(!fs::exists(refsDir())) return;
    for(auto& e:fs::directory_iterator(refsDir())){
        std::string name=e.path().filename().string();
        std::cout<<(name==cur?"* \033[32m":"  ")<<name<<"\033[0m\n";
    }
}

bool Repository::merge(const std::string& branchName){
    std::string ourHash=headHash(), theirHash=getRef(branchName);
    if(theirHash.empty()){std::cerr<<"error: branch '"<<branchName<<"' nahi mila\n";return false;}
    if(ourHash==theirHash){std::cout<<"Already up to date.\n";return true;}
    std::string lca=commitGraph_.findLCA(ourHash,theirHash);
    std::cout<<"LCA: "<<(lca.empty()?"(none)":lca.substr(0,7))<<"\n";
    auto ours=commitGraph_.lookup(ourHash), theirs=commitGraph_.lookup(theirHash);
    if(!ours||!theirs) return false;
    if(ours->commit.treeHash==theirs->commit.treeHash){
        std::cout<<"Merkle roots same -- nothing to merge.\n";return true;
    }
    for(auto& c:commitGraph_.getHistory(theirHash)){
        if(c.hash==ourHash){
            std::string head=readHEAD();
            if(head.rfind("ref: refs/heads/",0)==0) setRef(head.substr(16),theirHash);
            std::cout<<"Fast-forward to "<<theirHash.substr(0,7)<<"\n";
            return true;
        }
    }
    Commit mc=Commit::create(ours->commit.treeHash,ourHash,"User",
                              "Merge branch '"+branchName+"'");
    writeObject(mc.hash,mc.serialize());
    commitGraph_.insert(mc); commitGraph_.save(commitIdxFile());
    std::string head=readHEAD();
    if(head.rfind("ref: refs/heads/",0)==0) setRef(head.substr(16),mc.hash);
    std::cout<<"Merged -- commit "<<mc.hash.substr(0,7)<<"\n";
    return true;
}

std::string Repository::diff(const std::string& commitHash) const {
    std::ostringstream out;
    if(commitHash.empty()){
        out<<"Staged:\n";
        for(auto& [p,sf]:stagingArea_)
            out<<"  + "<<p<<" ("<<sf.blobHash.substr(0,8)<<"...)\n";
    } else {
        auto n=commitGraph_.lookup(commitHash);
        if(!n){out<<"Commit nahi mila\n";return out.str();}
        out<<"Commit: "<<commitHash.substr(0,7)<<"\nMsg: "<<n->commit.message<<"\n";
    }
    return out.str();
}

bool Repository::isRepo() const {
    return fs::exists(repoDir_)&&fs::is_directory(repoDir_);
}
std::string Repository::currentBranch() const {
    std::string h=readHEAD();
    if(h.rfind("ref: refs/heads/",0)==0) return h.substr(16);
    return "HEAD";
}
std::string Repository::headHash() const {
    std::string h=readHEAD();
    if(h.rfind("ref: refs/heads/",0)==0) return getRef(h.substr(16));
    return h;
}
void Repository::writeObject(const std::string& hash,const std::string& data) const {
    std::string dir=objectsDir()+"/"+hash.substr(0,2);
    fs::create_directories(dir);
    std::ofstream f(dir+"/"+hash.substr(2)); f<<data;
}
std::string Repository::readObject(const std::string& hash) const {
    std::ifstream f(objectsDir()+"/"+hash.substr(0,2)+"/"+hash.substr(2));
    if(!f) return ""; std::ostringstream ss; ss<<f.rdbuf(); return ss.str();
}
bool Repository::objectExists(const std::string& hash) const {
    return fs::exists(objectsDir()+"/"+hash.substr(0,2)+"/"+hash.substr(2));
}
void Repository::writeHEAD(const std::string& c) const {
    std::ofstream f(headFile()); f<<c;
}
std::string Repository::readHEAD() const {
    std::ifstream f(headFile()); if(!f) return "";
    std::string s; std::getline(f,s); return s;
}
void Repository::setRef(const std::string& branch,const std::string& hash) const {
    fs::create_directories(refsDir());
    std::ofstream f(refsDir()+"/"+branch); f<<hash;
}
std::string Repository::getRef(const std::string& branch) const {
    std::ifstream f(refsDir()+"/"+branch); if(!f) return "";
    std::string s; std::getline(f,s); return s;
}
void Repository::loadIndex(){
    stagingArea_.clear();
    std::ifstream f(indexFile()); if(!f) return;
    std::string line;
    while(std::getline(f,line)){
        if(line.empty()) continue;
        std::istringstream iss(line); StagedFile sf;
        std::getline(iss,sf.path,'|'); std::getline(iss,sf.blobHash,'|');
        stagingArea_[sf.path]=sf;
    }
}
void Repository::saveIndex() const {
    std::ofstream f(indexFile());
    for(auto& [p,sf]:stagingArea_) f<<p<<"|"<<sf.blobHash<<"\n";
}
Tree Repository::buildTree() const {
    std::vector<TreeEntry> entries;
    for(auto& [p,sf]:stagingArea_) entries.push_back({"blob",p,sf.blobHash});
    return Tree::create(entries);
}
