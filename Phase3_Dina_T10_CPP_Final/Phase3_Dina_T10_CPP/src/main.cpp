#include "Http.h"
#include <iostream>
int main(int argc,char** argv){
    using namespace campus;
    try{
        int port=8000;fs::path data="data/parking.txt",assets="static";
        for(int i=1;i<argc;++i){
            Text arg=argv[i];if(arg=="--help"){std::cout<<"CampusPark [--port 8000] [--data data/parking.txt] [--assets static]\n";return 0;}
            if(i+1>=argc)throw RuleError("Missing argument for "+arg);
            if(arg=="--port")port=integer(argv[++i],"Port");else if(arg=="--data")data=argv[++i];else if(arg=="--assets")assets=argv[++i];else throw RuleError("Unknown argument: "+arg);
        }
        if(port<1024||port>65535)throw RuleError("Choose a port between 1024 and 65535.");
        if(!fs::exists(assets/"style.css"))throw RuleError("Static directory missing. Run from project folder or use --assets.");
        Application app(data);WebController controller(app,assets);HttpServer server(controller,app);server.run(port);
    }catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<'\n';return 1;}return 0;
}
