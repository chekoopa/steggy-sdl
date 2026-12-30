#include "fossil_session.h"
#include "fossil_museum.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
namespace {
void expect(bool v,const char* m){if(!v){throw std::runtime_error(m);}}
std::unique_ptr<FossilRuntime> game(){return std::make_unique<FossilRuntime>(initialFossilRound(FossilMode::Strategic),FossilFragmentMask{1,1,{0}},772,true);}
void prepare(FossilRuntime& g){
 g.clearScriptedGrid();auto& grid=g.editField().grid;grid.originY=100;grid.lastRow=2;
 grid.cells[400]=1;grid.cells[500]=1;grid.cells[301]=50;grid.cells[302]=51;
 g.setScriptedReady(true);g.setGates({});g.shots().reset(QueuedEgg{1,0},QueuedEgg{2,0});
 for(int x=100;x<=400;++x){const auto shot=EggFlight::launch(250,EggFlight::aimAngle(250,x,30),1);
  const auto landing=shot.predictLanding(grid,g.field().config.width);if(!landing){continue;}
  auto copy=grid;copy.cells[std::size_t(landing->column*100+landing->row)]=1;copy.lastRow=std::max(copy.lastRow,float(landing->row));
  const auto r=resolveEggMatch(copy,*landing,1);if(r.matched.size()==3&&r.detached.size()==2){g.aim(x,30);expect(g.click().flightId.has_value(),"Fixture shot failed");return;}}
 throw std::runtime_error("No real support-match trajectory");
}
void headless(){
 bool rejected=false;try{FossilSession bad(nullptr);}catch(const std::invalid_argument&){rejected=true;}expect(rejected,"Missing game accepted");
 FossilSession s(game());s.update();const auto tick=s.runtime().ticks();
 expect(!s.supportsMuseum()&&!s.openMuseum()&&!s.museum()&&s.missingMuseumBackend(),"Missing factory concealed its boundary");
 s.update();expect(s.runtime().ticks()==tick,"Missing Museum backend kept simulating");
 FossilSession a(game());prepare(a.runtime());for(unsigned i=0;i<800&&!a.missingMuseumBackend();++i){a.update();}
 expect(a.runtime().fragmentCollected()&&a.runtime().collectionTicks()==400&&a.missingMuseumBackend()&&!a.museum()&&a.runtime().field().config.part==1,"Automatic boundary fabricated Museum or part2");
}
void realMuseum(const std::filesystem::path& data,const std::filesystem::path& output){
 SDL_SetMainReady();expect(SDL_Init(0)==0,SDL_GetError());struct Quit{~Quit(){SDL_Quit();}}quit;
 std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
 expect(bool(surface),SDL_GetError());std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
 expect(bool(renderer),SDL_GetError());const ImageLoader resources(data);std::filesystem::create_directories(output);
 constexpr Uint32 window=42;std::vector<FossilMuseumCollection> created;
 FossilSession s(game(),[&](const FossilMuseumCollection& state){created.push_back(state);return std::make_unique<FossilMuseum>(renderer.get(),window,resources,state);});
 const auto event=[&](Uint32 type,int x,int y,bool focus=true){SDL_Event e{};e.type=type;
  if(type==SDL_MOUSEMOTION){e.motion.windowID=window;e.motion.x=x;e.motion.y=y;}else{e.button.windowID=window;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;e.button.clicks=1;}
  return s.handleMuseumEvent(e,focus);};
 const auto capture=[&](const char* name){
  SDL_SetRenderDrawColor(renderer.get(),24,28,32,255);SDL_RenderClear(renderer.get());const auto before=s.museum()->ticks(),tick=s.runtime().ticks();const auto random=s.runtime().randomPreview();s.museum()->draw();
  expect(s.museum()->ticks()==before&&s.runtime().ticks()==tick&&s.runtime().randomPreview()==random,"Museum Draw advanced state");
  std::vector<std::uint32_t> pixels(640*480);expect(SDL_RenderReadPixels(renderer.get(),nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,SDL_GetError());
  auto* image=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),640,480,32,640*4,SDL_PIXELFORMAT_ARGB8888);expect(image!=nullptr,SDL_GetError());const int result=SDL_SaveBMP(image,(output/name).u8string().c_str());SDL_FreeSurface(image);expect(result==0,SDL_GetError());};
 event(SDL_MOUSEBUTTONDOWN,90,400);event(SDL_MOUSEBUTTONUP,109,402);expect(!s.museum(),"Release opened Museum without capture");
 expect(event(SDL_MOUSEBUTTONDOWN,109,402)&&s.museumButtonPressed(),"Sidebar did not capture down");
 s.handleMuseumEvent(SDL_Event{},false);event(SDL_MOUSEBUTTONUP,109,402);expect(!s.museum()&&!s.museumButtonPressed(),"Focus loss retained Sidebar capture");
 event(SDL_MOUSEBUTTONDOWN,109,402);event(SDL_MOUSEMOTION,80,330);event(SDL_MOUSEBUTTONUP,80,330);expect(!s.museum(),"Drag-out release activated Museum");
 event(SDL_MOUSEBUTTONDOWN,109,402);event(SDL_MOUSEBUTTONUP,109,402);
 expect(s.museum()&&s.runtime().museumActive()&&created.size()==1&&!s.museum()->revealing()&&s.runtime().scriptGates().inputBlocked580==1,"Sidebar failed to open actual Museum under game580 gate");
 const auto gameTick=s.runtime().ticks(),museumTick=s.museum()->ticks();const auto random=s.runtime().randomPreview();s.update();
 expect(s.runtime().ticks()==gameTick&&s.museum()->ticks()==museumTick+1&&s.runtime().randomPreview()==random,"Open Museum failed to freeze only gameplay");
 event(SDL_MOUSEBUTTONDOWN,610,440);auto gates=s.runtime().scriptGates();gates.countdown336=1;s.runtime().setGates(gates);
 for(int i=0;i<5;++i){s.update();}expect(s.museum()->page()==20&&s.runtime().ticks()==gameTick,"game336 freeze stopped held arrow");
 event(SDL_MOUSEMOTION,350,300);s.update();expect(s.museum()->page()==24,"Arrow drag-out lost capture");
 s.handleMuseumEvent(SDL_Event{},false);s.update();expect(s.museum()->page()==24,"Focus cancellation kept scrolling");
 gates.countdown336=0;s.runtime().setGates(gates);s.setPaused(true);const auto stopped=s.museum()->ticks();s.update();expect(s.museum()->ticks()==stopped&&s.runtime().ticks()==gameTick,"Pause advanced a Session owner");s.setPaused(false);capture("session-museum-manual.bmp");
 event(SDL_MOUSEBUTTONDOWN,109,402);event(SDL_MOUSEBUTTONUP,109,402);s.update();expect(!s.museum()&&!s.runtime().museumActive()&&s.runtime().ticks()==gameTick+1,"Manual close failed to resume gameplay same tick");
 expect(s.openMuseum()&&created.size()==2&&created.back().page==24&&s.museum()->page()==24,"Reopen discarded saved page");
 const auto close=s.museum()->closeBounds();event(SDL_MOUSEBUTTONDOWN,close.x+close.w/2,close.y+close.h/2);event(SDL_MOUSEBUTTONUP,close.x+close.w/2,close.y+close.h/2);const auto closeTick=s.runtime().ticks();s.update();expect(!s.museum()&&s.runtime().ticks()==closeTick+1,"Museum Close failed to resume game");
 prepare(s.runtime());for(unsigned i=0;i<800&&!s.museum();++i){s.update();}
 expect(s.museum()&&s.museum()->revealing()&&created.size()==3&&s.runtime().fragmentCollected()&&s.runtime().collectionTicks()==400,"Real type50 fall did not open automatic Museum at hold400");
 expect(std::all_of(created.back().collectedMasks.begin(),created.back().collectedMasks.end(),[](unsigned m){return m==0;}),"Automatic Museum received already-collected source masks");
 const auto tick=s.runtime().ticks();const int wait=s.museum()->revealWait(),y=s.museum()->entranceY();gates=s.runtime().scriptGates();gates.countdown336=1;s.runtime().setGates(gates);event(SDL_MOUSEBUTTONDOWN,610,440);s.update();
 expect(s.museum()->revealWait()==wait&&s.museum()->entranceY()==y&&s.runtime().ticks()==tick,"game336 advanced reveal, entrance or gameplay");
 event(SDL_MOUSEBUTTONUP,610,440);gates.countdown336=0;s.runtime().setGates(gates);s.update();expect(s.museum()->entranceY()<y&&s.runtime().ticks()==tick,"Museum animation failed to resume independently");capture("session-museum-automatic.bmp");
 // +52 blocks only Rex; first-fragment wait is +40 and permits Sidebar close.
 expect(s.museum()->revealWait()>0&&s.openMuseum(),"Reveal wait incorrectly blocked native Sidebar continuation");s.update();
 expect(!s.museum()&&s.nextFragmentUnsupported()&&s.runtime().field().config.part==1&&s.runtime().ticks()==tick&&!s.openMuseum(),"Automatic close replayed part1 or invented part2");
 for(int i=0;i<20;++i){s.update();}expect(s.runtime().ticks()==tick,"Part2 boundary kept simulating");
}
}
int main(int argc,char** argv){try{
 expect(argc==1||argc==3,"Expected optional data directory and output directory");headless();
 if(argc==3){realMuseum(std::filesystem::u8path(argv[1]),std::filesystem::u8path(argv[2]));}
 std::cout<<"Fossil Session capture, clocks, Museum ownership/page/close and collection boundary passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
