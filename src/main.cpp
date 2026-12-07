#include "rendering/prototype.h"
#include <iostream>
int main(int argc,char** argv){try{return unweave::view::run_game(argc,argv);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
