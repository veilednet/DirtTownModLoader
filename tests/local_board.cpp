#include "../src/kit_bring.cpp"
#include <cassert>
#include <set>

namespace cfg {bool ModderMode(){return false;}}
namespace ml {int PosSlot(){return 30;} bool SiteCountList(){return false;}}
namespace net {
int Simulator(uintptr_t,uint64_t){return 0;}
bool SimulatedHere(uintptr_t,uint64_t){return true;}
uint32_t SpawnBesideRva(){return 0;}
bool Online(uintptr_t){return false;}
bool IsHost(uintptr_t){return true;}
}
using namespace kbr;
namespace {
struct Row { const char *key,*display,*lower; uint64_t type; };
Row rows[]={{"truck",nullptr,nullptr,0x100},{"keemm4_379_tractor",nullptr,nullptr,0x100},
            {"mod_lowboy",nullptr,nullptr,0x100},{"mod_flatbed",nullptr,nullptr,0x102}};
std::set<std::string> board;
uintptr_t lookup(uintptr_t s,const char* key,uint64_t n){
    return board.count(std::string(key,n))?s+64:s+8;
}
void insert(uintptr_t,const GStr* key){
    assert(board.insert(std::string(key->p,key->n)).second);
}
void* catalog(void* out){
    auto& span=*static_cast<uintptr_t(*)[2]>(out);
    span[0]=uintptr_t(rows);span[1]=4;return out;
}
}
int main(){
    alignas(32) static uint8_t scene[0x20000],machine[0x2000];
    uintptr_t site=uintptr_t(scene),m=uintptr_t(machine);
    uint8_t state[1]={2},owner[1]={1};
    B=&k2d4d;SetFind=lookup;CatalogGame=catalog;g_catStock=1;
    FindMine=[](uintptr_t,int,const GStr*){return 0;};
    InsertLocal=insert;
    auto init=[&](unsigned off,auto ptr){
        memcpy(scene+off,&ptr,8);ptr++;memcpy(scene+off+8,&ptr,8);
    };
    init(B->mach,&m);init(B->state,state);init(B->owner,owner);
    auto name=[&](const char* key){GStr g{key,strlen(key)};memcpy(machine+8,&g,sizeof(g));};
    name("delivered_keemm4_379_tractor_2");
    assert(Claim(site,0));assert(Claim(site,0));
    assert(board.count("keemm4_379_tractor"));
    name("mod_lowboy");owner[0]=2;
    assert(!Claim(site,0) && owner[0]==2 && FindOwned(site,"mod_lowboy")==UINT64_MAX);
    state[0]=0;owner[0]=0;assert(!Claim(site,0) && !owner[0]);
    state[0]=2;scene[0x15e98]=1;assert(!RegisterLocal(site,"mod_lowboy"));
    scene[0x15e98]=0;assert(Claim(site,0) && owner[0]==1 && board.count("mod_lowboy"));
    name("mod_flatbed_old");assert(!RegisterLocal(site,"mod_flatbed"));
    name("mod_flatbed");assert(!RegisterLocal(site,"unlisted"));
    assert(Claim(site,0) && board.count("mod_flatbed"));
    name("truck");assert(!RegisterLocal(site,"truck"));
    assert(board.size()==3);
    puts("PASS staging3 local station ownership, duplicate, foreign, world, online and unknown rows");
}
namespace ml { void Toast(const char*){} }
