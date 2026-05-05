
#include "repository.h"
#include <iostream>
#include <string>
#include <vector>

void printHelp(){
    std::cout<<"\nMiniGit++ -- Optimized VCS\n"
             <<"  init                 Repo initialize karo\n"
             <<"  add <file>           File stage karo\n"
             <<"  commit -m <msg>      Commit banao\n"
             <<"  log                  History dekho\n"
             <<"  status               Status dekho\n"
             <<"  branch <name>        Branch banao\n"
             <<"  branch -l            Branches list karo\n"
             <<"  checkout <name>      Branch switch karo\n"
             <<"  merge <name>         Branch merge karo\n"
             <<"  diff [<hash>]        Diff dekho\n"
             <<"  help                 Yeh help\n\n";
}

int main(int argc,char* argv[]){
    if(argc<2){printHelp();return 0;}
    std::vector<std::string> args(argv+1,argv+argc);
    std::string cmd=args[0];
    Repository repo(".");

    if(cmd=="init"){ repo.init(); return 0; }

    if(cmd!="help"&&!repo.isRepo()){
        std::cerr<<"fatal: MiniGit++ repo nahi hai. Pehle init chalao.\n";
        return 1;
    }
    if(cmd=="add"){
        if(args.size()<2){std::cerr<<"Usage: minigit add <file>\n";return 1;}
        for(size_t i=1;i<args.size();++i) repo.add(args[i]);
    } else if(cmd=="commit"){
        std::string msg,author="User";
        for(size_t i=1;i<args.size();++i){
            if(args[i]=="-m"&&i+1<args.size()) msg=args[++i];
            else if(args[i]=="--author"&&i+1<args.size()) author=args[++i];
        }
        if(msg.empty()){std::cerr<<"error: -m <message> zaroori hai\n";return 1;}
        repo.commit(msg,author);
    } else if(cmd=="log"){
        int lim=10;
        for(size_t i=1;i<args.size();++i)
            if(args[i]=="--limit"&&i+1<args.size()) lim=std::stoi(args[++i]);
        repo.log(lim);
    } else if(cmd=="status"){ repo.status();
    } else if(cmd=="diff"){
        std::cout<<repo.diff(args.size()>1?args[1]:"");
    } else if(cmd=="branch"){
        if(args.size()<2||args[1]=="-l") repo.listBranches();
        else repo.branch(args[1]);
    } else if(cmd=="checkout"){
        if(args.size()<2){std::cerr<<"Usage: minigit checkout <branch>\n";return 1;}
        repo.checkout(args[1]);
    } else if(cmd=="merge"){
        if(args.size()<2){std::cerr<<"Usage: minigit merge <branch>\n";return 1;}
        repo.merge(args[1]);
    } else if(cmd=="help"){ printHelp();
    } else { std::cerr<<"Unknown command: "<<cmd<<"\n"; return 1; }
    return 0;
}
