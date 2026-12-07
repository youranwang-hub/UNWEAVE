#include "application/game_controller.h"
#include <iostream>
#include <stdexcept>
using namespace unweave;
int main(){try{
    auto check=[](bool ok,const char* text){if(!ok)throw std::runtime_error(text);};
    GameController game;const auto initial=game.state().grid().cells();
    check(game.request_extract(1),"blocked request");check(!game.animation().result().success,"real blocker");
    check(!game.request_extract(2),"reject concurrent transaction");game.reset();
    check(game.state().grid().cells()==initial,"busy reset ignored");game.update(1);
    check(game.state().grid().cells()==initial,"failure changes no occupancy");
    for(int id:{2,1,3}){
        check(game.request_extract(id),"reference action");check(game.animation().result().success,"reference simulation");
        const auto before=game.state().grid().cells();game.update(0.01f);
        check(game.state().grid().cells()==before,"must not commit during animation");
        check(!game.request_extract(id),"busy guard");game.update(100);
        check(game.state().consistent(),"post-animation consistency");
    }
    check(game.complete() && game.state().arrow(3).removed && game.state().arrow(4).removed,"full prototype clear with pair");
    game.reset();check(game.state().grid().cells()==initial && !game.complete(),"reset");
    std::cout<<"controller transactions passed\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
