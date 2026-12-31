#include "../src/kit_bring.cpp"
#include <cassert>
#include <set>

namespace cfg {bool ModderMode(){return false;}}
namespace ml {int PosSlot(){return kbr::Staging4(kbr::B) ? 31 : 30;}}
namespace net {
int Simulator(uintptr_t,uint64_t){return 0;}
bool SimulatedHere(uintptr_t,uint64_t){return true;}
uint32_t SpawnBesideRva(){return 1;}
bool online=false;
bool Online(uintptr_t){return online;}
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
void OnFootOff(){FootMode=[](uintptr_t){return false;};}
// Native plugins can ask for PlayerPos even when the spawner, Luau and developer tools are off.
void PositionWithoutSpawner(){
    alignas(8) uint8_t figure[0x1200]{};
    double standing[3]={100,30,200};
    memcpy(figure+0x1140,standing,sizeof standing);
    std::vector<uint8_t> image;
    for (auto build : kLightBuilds) {
        B=&kD688; // no InitLight
        auto routine = [&](uint32_t rva, const char* bytes) {
            image.resize(std::max(image.size(),rva+strlen(bytes)/2));
            for (size_t i=0; i<strlen(bytes)/2; ++i) {
                unsigned byte;
                assert(sscanf_s(bytes+2*i,"%2x",&byte)==1);
                image[rva+i]=uint8_t(byte);
            }
        };
        routine(build->centre,build->hCentre);
        uint32_t call = build == &k8bc7 ? 0xD198FB : build == &kD928 ? 0xC393DB : 0;
        if (call) routine(call,build==&k8bc7?"4883e3e04889fa4889c5488b074889d9ff90f8000000":
                                              "4883e3e04889fa4889c5488b074889d9ff9000010000");
        assert(kit::bring::InitPosition(image.data(),build->id));
        assert(poseSlot==(call?ml::PosSlot()+1:0));
        if (call) {
            PoseFn table[33]={};
            auto ptr=table;
            auto machine=uintptr_t(&ptr);
            float f[3]={1,2,3};
            assert(!kit::bring::MachineForward(machine,f));
            table[poseSlot]=[](VehiclePose* p,uintptr_t){p->axes[2][0]=NAN;return p;};
            assert(!kit::bring::MachineForward(machine,f));
            assert(f[0]==1 && f[1]==2 && f[2]==3);
            table[poseSlot]=[](VehiclePose* p,uintptr_t){
                p->axes[2][0]=-.8f;p->axes[2][1]=.6f;return p;
            };
            assert(kit::bring::MachineForward(machine,f));
            assert(f[0]==-.8f && f[1]==.6f && f[2]==0);
            image[call+18]^=1;
            assert(kit::bring::InitPosition(image.data(),build->id));
            assert(!poseSlot && !kit::bring::MachineForward(machine,f));
        }
        // Stand in for the game routine. Its result must only be used on older builds.
        Centre=[](double* p,uintptr_t){p[0]=-1;p[1]=-2;p[2]=-3;return p;};
        double xyz[3]{};
        assert(kit::bring::FigureCentre(uintptr_t(figure),xyz));
        if (SevOf(build)) assert(!memcmp(xyz,standing,sizeof xyz));
        else assert(xyz[0]==-1 && xyz[1]==-2 && xyz[2]==-3);
    }
    g_ib=nullptr;
    Centre=nullptr;
    puts("PASS on-foot SDK position and vehicle forward without the spawner");
}
// world.move on a site where a machine was removed: its slot stays in the list, empty.
void MoveAfterRemove(){
    alignas(32) static uint8_t scene[0x20000],first[0x2000],second[0x2000];
    const uintptr_t site=uintptr_t(scene);
    auto name=[](uint8_t* m,const char* key){GStr g{key,strlen(key)};memcpy(m+8,&g,sizeof g);};
    name(first,"truck");name(second,"delivered_crane");
    static int moves;
    moves=0;g_ok=true;
    Put=[](uintptr_t,uint64_t i,uint64_t,const float* p,int){
        assert(i==2 && p[0]==10 && p[1]==20);++moves;return true;
    };
    for (auto build : {&k2d4d, &k8bc7, &kC0b4, &k778e, &kB9b1, &kD928}) {
        B=build;
        uintptr_t slots[3]={uintptr_t(first),0,uintptr_t(second)};
        const uint64_t list[3]={uintptr_t(slots),B->counted?3:uintptr_t(slots+3),B->counted?3:uintptr_t(slots+3)};
        memcpy(scene+B->mach,list,sizeof list);
        moves=0;
        assert(kit::bring::MoveTo(site,"delivered_crane",10,20,0)==1 && moves==1);
        assert(kit::bring::MoveTo(site,"gone",10,20,0)==0 && moves==1);
        memset(scene,0,sizeof scene);
    }
    g_ok=false;Put=nullptr;
    puts("PASS a script moves a machine after another one was removed");
}
int main(){
    PositionWithoutSpawner();
    MoveAfterRemove();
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

    // Both builds use counted lists, but only staging4 passes a length-first view to unlock.
    for (auto build : {&k8bc7, &kC0b4, &k778e, &kB9b1, &kD928}) {
        B=build;
        board.clear();
        OwnGame=[](uintptr_t, const void* args, bool announce, int player) {
            assert(!announce && player==-1);
            uintptr_t words[2];memcpy(words,args,sizeof words);
            int len=Staging4(B) ? 0 : 1;
            assert(words[len]==5 && !memcmp((const void*)words[1-len],"truck",5));
            board.insert("truck");
        };
        // 27634278 keeps the owned rows in an object the site points to: without it nothing is owned or taken
        static uint64_t account[32];
        const bool via=site_field::Where(1<<20,0)==1<<20 && (B->owned & site_field::kVia);
        assert(via==(B==&k778e || B==&kB9b1 || B==&kD928));
        if (via) {
            memset(scene+site_field::Pointer(B->owned),0,8);
            assert(!OwnedSet(site) && !IsOwned(site,"truck") && !Unown(site,"truck"));
        }
        auto accountOn=[&]{if(via){auto p=uintptr_t(account);memcpy(scene+site_field::Pointer(B->owned),&p,8);
            assert(OwnedSet(site)==p);}};
        accountOn();
        assert(OwnBody(site,"truck") && board.count("truck"));
        assert(SevOf(B) && SevOf(B)->max==20);
        static uint8_t two[2][0x2000];
        memset(scene,0,sizeof scene);board.clear();accountOn();
        uintptr_t both[2]={uintptr_t(two[0]),uintptr_t(two[1])};
        uint8_t st2[2]={2,2},ow2[2]={2,1};
        auto counted=[&](unsigned off,const void* ptr,uint64_t n){memcpy(scene+off,&ptr,8);memcpy(scene+off+8,&n,8);memcpy(scene+off+16,&n,8);};
        counted(B->mach,both,2);counted(B->state,st2,2);counted(B->owner,ow2,2);
        static const GStr lowboy{"mod_lowboy",10};
        for(auto& t:two){GStr g{"delivered_mod_lowboy",20};memcpy(t+8,&g,sizeof g);}
        assert(Count(site)==2 && Mach(site,1)==both[1] && !Mach(site,2));
        assert(!IsMineNow(site,0) && IsMineNow(site,1) && !IsMineNow(site,2));
        int32_t seat=-1;memcpy(scene+B->seat,&seat,4);
        OnFootOff();
        RowOf=[](uintptr_t,uint64_t)->const void*{
            return Staging4(B) ? (const void*)lowboy.p : (const void*)&lowboy;
        };
        static int refused;
        refused=-1;
        SendCheck=[](uintptr_t,int,int i)->const char*{return i==refused?"it carries a load":nullptr;};
        char why[128]="";
        assert(NearestOf(site,"mod_lowboy",why,sizeof why)==1);            // the other player's is left alone
        ow2[0]=1;refused=0;assert(NearestOf(site,"mod_lowboy",why,sizeof why)==1);
        ow2[1]=0;assert(NearestOf(site,"mod_lowboy",why,sizeof why)==-1 && !strcmp(why,"it carries a load"));
        assert(NearestOf(site,"mod_flatbed",why,sizeof why)==-1 && !strcmp(why,"none of yours is on the site"));
        // The first Remove keeps the row. The last one also takes it off the board.
        board.insert("mod_lowboy");
        ow2[1]=1;refused=-1;
        Unlink=[](uintptr_t node,uintptr_t){assert(board.erase("mod_lowboy")==1);return node;};
        StrDtor=[](uintptr_t){};
        Free=[](void*,uint64_t){};
        *(uint64_t*)(OwnedSet(site)+0x28)=1;
        SendOne=[](uintptr_t s,int i,void*) {
            assert(i==0 || i==1);
            At<uintptr_t*>(s+B->mach)[i]=0;
            return i;
        };
        assert(RemoveNearest(site,"mod_lowboy",why,sizeof why) && !both[0] && both[1]);
        assert(board.count("mod_lowboy"));
        assert(RemoveNearest(site,"mod_lowboy",why,sizeof why) && !both[1]);
        assert(!board.count("mod_lowboy") && !*(uint64_t*)(OwnedSet(site)+0x28));
        uint64_t wild=1u<<20;memcpy(scene+B->mach+8,&wild,8);assert(!Count(site));
    }
    puts("PASS public and staging4 unlock, counted lists, several of a kind, foreign and refused machines");
    // The native order first puts the new machine at the station. Only the new, owned
    // slot may be moved, even if an older excavator of the same class is already on site.
    for (auto build : {&k8bc7, &kC0b4, &k778e, &kB9b1, &kD928}) {
    memset(scene,0,sizeof scene);
    B=build;
    static uintptr_t slots[3],figures[8];
    static uint8_t owners[3];
    owners[0]=0;owners[1]=owners[2]=1;
    static uint8_t excavator[0x2000],fresh[0x2000];
    slots[0]=m;slots[1]=uintptr_t(excavator);slots[2]=0;
    figures[2]=m;
    auto list=[&](unsigned off,void* data){
        uint64_t triple[]={uintptr_t(data),3,3};
        memcpy(scene+off,triple,sizeof triple);
    };
    list(B->mach,slots);list(B->owner,owners);list(B->avatars,figures);
    FootMode=[](uintptr_t){return true;};
    // the figure's own position counts, not the routine for machine bodies
    Centre=[](double* p,uintptr_t){p[0]=-9999;p[2]=-9999;return p;};
    {double at[3]={100,30,200};memcpy(machine+0x1140,at,sizeof at);}
    static const char* id;
    id="excavator";
    static GStr idString;
    RowOf=[](uintptr_t,uint64_t)->const void*{
        idString={id,strlen(id)};
        return Staging4(B) ? (const void*)id : (const void*)&idString;
    };
    static int orders,moves;
    static bool clear;
    orders=moves=0;clear=true;
    // where the game put it: at the station, 500 m off
    static double stands[4];
    stands[0]=600;stands[1]=30;stands[2]=200;
    static uintptr_t table[40];
    table[ml::PosSlot()]=uintptr_t(+[](double* p,uintptr_t){memcpy(p,stands,sizeof stands);return p;});
    {uintptr_t t=uintptr_t(table);memcpy(fresh,&t,8);}
    NativeBesideFn order=[](uintptr_t,const NStr* r,void*,uint32_t flag){
        assert(!flag && !strcmp(r->p,"excavator"));
        ++orders;slots[2]=uintptr_t(fresh);return 2;
    };
    g_ib=reinterpret_cast<uint8_t*>(uintptr_t(order)-net::SpawnBesideRva());
    Fee=[](uintptr_t,const GStr*){return 200.;};
    Vehicles=[](uintptr_t){return 2;};
    Foot=[](uintptr_t,uint64_t i,uint64_t,void*){assert(i==2);return true;};
    Ring=[](uintptr_t,void*,float x,float z,float,float,float,float,float* ox,float* oz,int){
        assert(x==100 && z==200);*ox=x+5;*oz=z;return clear;
    };
    Put=[](uintptr_t,uint64_t i,uint64_t,const float* p,int){
        assert(i==2 && p[0]==105 && p[1]==200);++moves;return true;
    };
    char note[128]{};
    auto bring=[&](){assert(DeliverBody(site,"excavator",false,note,sizeof note)==1);};
    bring();
    assert(orders==1 && moves==1 && strstr(note,"beside you"));
    bring(); // Native result points at an already occupied slot.
    assert(moves==1 && strstr(note,"unconfirmed"));
    slots[2]=0;id="excavator_bucket";bring();
    assert(moves==1 && strstr(note,"unconfirmed"));
    slots[2]=0;id="excavator";owners[2]=2;bring();
    assert(moves==1 && strstr(note,"unconfirmed"));
    slots[2]=0;owners[2]=1;clear=false;bring();
    assert(orders==5 && moves==1 && strstr(note,"no clear spot"));
    clear=true;slots[2]=0;stands[0]=108;bring();                  // the game already put it beside you
    assert(moves==1 && strstr(note,"beside you"));
    slots[2]=0;stands[0]=600;net::online=true;bring();            // online its own spot stays, and is named
    assert(moves==1 && strstr(note,"at the station"));
    slots[2]=0;stands[0]=108;bring();
    assert(moves==1 && strstr(note,"beside you"));
    net::online=false;

    // From a seat the loader tries the other destination when the first has no space.
    FootMode=[](uintptr_t){return false;};
    int32_t seat=1;memcpy(scene+B->seat,&seat,4);
    {uintptr_t t=uintptr_t(table);memcpy(excavator,&t,8);}
    stands[0]=100;
    Rot=[](float* q,uintptr_t){q[0]=q[1]=q[2]=0;q[3]=1;return q;};
    Refuse=[](uintptr_t,int,const GStr*)->const char*{return nullptr;};
    Make=[](uintptr_t,const GStr*){assert(!slots[2]);slots[2]=uintptr_t(fresh);return 2;};
    Give=[](uintptr_t,uint64_t i,int){assert(i==2);};
    static bool stationExists,stationClear;
    static int charges,returned,placed;
    Charge=[](uintptr_t,double fee,const GStr*){assert(fee==200);++charges;};
    g_recovery=0x1198;
    static bool kept;
    kept=false;
    SendOne=[](uintptr_t s,int i,void*){
        assert(i==2 && At<float>(s+g_recovery)==0);                 // no recovery is billed for it
        if(kept)return -1;
        ++returned;slots[i]=0;return i;
    };
    {float fee=100;memcpy(scene+g_recovery,&fee,4);}
    Station=[](uintptr_t,const double*,uintptr_t)->uintptr_t{return stationExists?1:0;};
    Beside=[](uintptr_t,uintptr_t st,void*,float* x,float* z,float* yaw,int checkSpot){
        assert(st==1 && checkSpot==1);*x=600;*z=200;*yaw=0;return stationClear;
    };
    Foot=[](uintptr_t,uint64_t i,uint64_t,void*){assert(i==1 || i==2);return true;};
    Free=[](void*,uint64_t){assert(false && "the fixture owns no footprint buffers");};
    Put=[](uintptr_t,uint64_t i,uint64_t,const float* p,int){
        assert(i==2 && !placed);placed=int(p[0]);return true;
    };
    auto seated=[&](bool station,bool nearby,bool room,int expectedX,const char* message){
        slots[2]=0;charges=returned=placed=0;clear=nearby;stationClear=room;
        int result=DeliverBody(site,"excavator",station,note,sizeof note);
        const bool delivered=expectedX!=0;
        assert(result==(delivered?1:-1) && placed==expectedX);
        assert(strstr(note,message));
        assert(charges==int(delivered) && bool(slots[2])==delivered);
        assert(At<float>(site+g_recovery)==100);
        // A direct station request is refused before creating a machine if no station exists.
        const bool refused=station && !stationExists;
        assert(returned==int(!delivered && !refused));
    };
    stationExists=true;
    seated(false,true,true,105,"delivered beside you");
    seated(true,true,true,600,"waiting at the station");
    seated(true,true,false,105,"no room at the station, beside you");
    seated(false,false,true,600,"delivered at the station");
    seated(false,false,false,0,"no flat, clear ground");
    stationExists=false;
    seated(false,false,false,0,"no flat, clear ground");
    seated(true,true,false,0,"no forward station");

    // On foot the game refuses the order when the station has no free ground: it still comes to you.
    FootMode=[](uintptr_t){return true;};
    stationExists=true;stands[0]=600;
    order=[](uintptr_t,const NStr*,void* why,uint32_t){
        static const char text[]="there is no flat, dry, clear ground beside the forward station for it";
        auto s=(NStr*)why;s->p=text;s->n=sizeof text-1;return -1;
    };
    g_ib=reinterpret_cast<uint8_t*>(uintptr_t(order)-net::SpawnBesideRva());
    seated(false,true,false,105,"delivered beside you");
    seated(false,false,false,0,"clear ground for it near you");
    kept=true;                                                     // the game would not take it back: it is yours, for its price
    slots[2]=0;charges=placed=0;clear=stationClear=false;
    assert(DeliverBody(site,"excavator",false,note,sizeof note)==1 && slots[2] && charges==1 && strstr(note,"left where it was made"));
    kept=false;
    slots[2]=0;charges=0;clear=true;g_recovery=0;                  // the fee's place is not known: the game's answer stands
    assert(DeliverBody(site,"excavator",false,note,sizeof note)==-1 && !slots[2] && !charges);
    g_recovery=0x1198;
    slots[2]=0;charges=placed=0;clear=true;
    Refuse=[](uintptr_t,int,const GStr*)->const char*{return "this site has its 20 vehicles";};
    assert(DeliverBody(site,"excavator",false,note,sizeof note)==-1 && !slots[2] && !charges && strstr(note,"beside the forward station"));
    Refuse=[](uintptr_t,int,const GStr*)->const char*{return nullptr;};
    net::online=true;                                              // in a session the game's answer stands
    assert(DeliverBody(site,"excavator",false,note,sizeof note)==-1 && !slots[2] && !charges);
    net::online=false;
    assert(DeliverBody(site,"excavator",true,note,sizeof note)==-1 && !slots[2] && !charges); // asked for the station
    }
    puts("PASS on foot with no room at the station: brought to you, the game's rules, sessions and station orders kept");
    puts("PASS seated delivery, both fallbacks, missing station, cleanup and fees");
    puts("PASS public and staging4 paid delivery near you, already there, online, fresh slot, exact class, local owner and blocked ground");
    return 0;
}
namespace ml { void Toast(const char*){} }
