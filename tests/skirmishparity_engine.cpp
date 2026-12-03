// Private native probe: skirmish gives the local player the same rules as the campaign. Never ship.
#include "function.h"
#include "campaigntech.h"
#include "campaigndefense.h"
#include "campaignperks.h"
#include "campaignenemies.h"
#include "campaignwaves.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
static int failures;
static void Check(const char* name,bool ok){std::printf("%s %s\n",ok?"PASS":"FAIL",name);std::fflush(stdout);if(!ok)++failures;}
static void Check(const std::string& name,bool ok){Check(name.c_str(),ok);}
static HousesType PH=HOUSE_NONE,EH=HOUSE_NONE;
static void Clear(){for(int i=Units.Count()-1;i>=0;--i)Units.Ptr(i)->Limbo();for(int i=Infantry.Count()-1;i>=0;--i)Infantry.Ptr(i)->Limbo();for(int i=Buildings.Count()-1;i>=0;--i)Buildings.Ptr(i)->Limbo();for(int i=Aircraft.Count()-1;i>=0;--i)Aircraft.Ptr(i)->Limbo();}
static bool Put(TechnoClass* obj,CELL prefer){for(int radius=0;radius<20;++radius)for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx){if(MAX(ABS(dx),ABS(dy))!=radius)continue;int x=Cell_X(prefer)+dx,y=Cell_Y(prefer)+dy;if(x<0||x>=MAP_CELL_W||y<0||y>=MAP_CELL_H)continue;CELL cell=XY_Cell(x,y);if(Map.In_Radar(cell)&&obj->Can_Enter_Cell(cell)==MOVE_OK&&obj->Unlimbo(Cell_Coord(cell),DIR_N))return true;}return false;}
static CELL Center(){return XY_Cell(Map.MapCellX+Map.MapCellWidth/2,Map.MapCellY+Map.MapCellHeight/2);}
static CELL placedBuildingCell;
static bool PlaceBuilding(HouseClass* house,BuildingClass* obj){for(int y=Map.MapCellY;y<Map.MapCellY+Map.MapCellHeight;++y)for(int x=Map.MapCellX;x<Map.MapCellX+Map.MapCellWidth;++x){CELL c=XY_Cell(x,y);if(obj->Class->Legal_Placement(c)&&house->Place_Object(RTTI_BUILDINGTYPE,c)){placedBuildingCell=c;return true;}}return false;}
static void Quiet(){PlayerWins=PlayerLoses=false;if(PlayerPtr)PlayerPtr->IsToWin=PlayerPtr->IsToLose=PlayerPtr->IsToDie=false;for(int i=0;i<Triggers.Count();++i)Triggers.Ptr(i)->Action=TriggerClass::ACTION_NONE;}

static bool Start_Skirmish(HousesType side)
{
    GameToPlay=GAME_SKIRMISH;GameActive=true;Frame=0;PlayerWins=PlayerLoses=false;
    DoList.Init();OutList.Init();Special.Init();
    ScenPlayer=SCEN_PLAYER_MPLAYER;ScenDir=SCEN_DIR_EAST;ScenVar=SCEN_VAR_A;Scen.Scenario=1;
    MPlayerCount=1;MPlayerHouse=side;MPlayerColorIdx=0;MPlayerLocalID=Build_MPlayerID(MPlayerColorIdx,MPlayerHouse);MPlayerID[0]=MPlayerLocalID;
    std::strcpy(MPlayerNames[0],"Player");MPlayerGhosts=2;MPlayerBases=1;MPlayerCredits=10000;MPlayerTiberium=1;MPlayerGoodies=0;MPlayerUnitCount=0;
    Set_Scenario_Name(Scen.ScenarioName,Scen.Scenario,ScenPlayer,ScenDir,ScenVar);
    if(!Read_Scenario(Scen.ScenarioName)||!PlayerPtr)return false;
    PH=PlayerPtr->Class->House;EH=HOUSE_NONE;
    for(int i=0;i<Houses.Count();++i){auto h=Houses.Ptr(i);if(h&&h->IsActive&&!h->IsHuman&&h->Class->House>=HOUSE_MULTI1&&EH==HOUSE_NONE)EH=h->Class->House;}
    std::printf("SKIRMISH side=%s map=%s player=%s actlike=%d enemy=%d human=%d game=%d\n",side==HOUSE_GOOD?"GDI":"Nod",Scen.ScenarioName,PlayerPtr->Class->IniName,int(PlayerPtr->ActLike),int(EH),int(PlayerPtr->IsHuman),int(GameToPlay));
    return EH!=HOUSE_NONE&&GameToPlay==GAME_SKIRMISH;
}
static int Mission_Catalog(HousesType side)
{
    GameToPlay=GAME_NORMAL;GameActive=true;Frame=0;
    char mission[]="SCG01EA";if(side==HOUSE_BAD)std::strcpy(mission,"SCB01EA");
    ScenPlayer=side==HOUSE_GOOD?SCEN_PLAYER_GDI:SCEN_PLAYER_NOD;Scen.Scenario=1;ScenDir=SCEN_DIR_EAST;ScenVar=SCEN_VAR_A;
    if(!Read_Scenario(mission)||!PlayerPtr)return -1;
    int n=0;const RTTIType kinds[]={RTTI_BUILDINGTYPE,RTTI_UNITTYPE,RTTI_INFANTRYTYPE,RTTI_AIRCRAFTTYPE};const int counts[]={STRUCT_COUNT,UNIT_COUNT,INFANTRY_COUNT,AIRCRAFT_COUNT};
    for(int k=0;k<4;++k)for(int id=0;id<counts[k];++id)if(Campaign_All_Tech_Type(Fetch_Techno_Type(kinds[k],id),PlayerPtr))++n;
    std::printf("MISSION side=%d catalog=%d\n",int(side),n);return n;
}

static void Production(const char* tag,int missionCatalog)
{
    auto p=PlayerPtr;std::string t(tag);
    Check(t+": all-tech is on for the skirmish player",Campaign_All_Tech(p));
    Check(t+": local-player campaign perks are on",Campaign_Local_Player(p));
    Quiet();Clear();Frame=100;p->Credits=500000;p->Tiberium=0;
    auto anchor=new InfantryClass(INFANTRY_E1,PH);Check(t+": place lone soldier without base",Put(anchor,Center()));
    p->BuildingFactories=p->UnitFactories=p->InfantryFactories=p->AircraftFactories=0;
    p->IsRecalcNeeded=true;p->AI();Map.Activate(1);Map.Recalc();
    const RTTIType kinds[]={RTTI_BUILDINGTYPE,RTTI_UNITTYPE,RTTI_INFANTRYTYPE,RTTI_AIRCRAFTTYPE};const int counts[]={STRUCT_COUNT,UNIT_COUNT,INFANTRY_COUNT,AIRCRAFT_COUNT};
    int total=0,listed=0,begun=0,done=0,placed=0;
    for(int k=0;k<4;++k)for(int id=0;id<counts[k];++id){
        auto type=Fetch_Techno_Type(kinds[k],id);if(!Campaign_All_Tech_Type(type,p))continue;++total;
        bool inSidebar=!Map.Add(kinds[k],id);listed+=inSidebar;
        p->Credits=500000;p->Tiberium=0;int cash=p->Available_Money();
        bool ok=p->Begin_Production(kinds[k],id)==PROD_OK;begun+=ok;
        auto factory=p->Fetch_Factory(kinds[k]);
        if(!ok||!factory){std::printf("SKIRMISH %s cannot begin %s\n",tag,type->IniName);continue;}
        auto obj=factory->Get_Object();int price=obj->PurchasePrice;bool wall=k==0&&static_cast<BuildingClass*>(obj)->Class->IsWall;
        int ticks=0;while(!factory->Has_Completed()&&ticks<10000){++Frame;factory->AI();++ticks;}
        done+=factory->Has_Completed();
        bool good=false;
        if(k==0){auto b=static_cast<BuildingClass*>(obj);good=p->Manual_Place(nullptr,b)&&PlaceBuilding(p,b);if(good&&wall)good=Map[placedBuildingCell].Overlay!=OVERLAY_NONE;else if(good)good=b->IsActive&&!b->IsInLimbo&&b->House==p;}
        else good=p->Place_Object(kinds[k],CELL(-1))&&obj->IsActive&&!obj->IsInLimbo&&obj->House==p;
        if(!good){std::printf("SKIRMISH %s failed to place %s\n",tag,type->IniName);p->Abandon_Production(kinds[k]);Map.PendingObject=nullptr;Map.PendingObjectPtr=nullptr;}
        placed+=good;
        int expect=cash-price+(k==2?100000:0);
        if(good&&p->Available_Money()!=expect){std::printf("SKIRMISH %s money %s got=%d expect=%d\n",tag,type->IniName,p->Available_Money(),expect);Check(t+": price and infantry reward match the campaign",false);}
        if(good&&!wall&&k!=0&&obj->IsActive)delete obj;
    }
    std::printf("SKIRMISH %s catalog=%d mission=%d listed=%d begun=%d completed=%d placed=%d\n",tag,total,missionCatalog,listed,begun,done,placed);
    Check(t+": catalog equals the mission catalog",total>40&&total==missionCatalog);
    Check(t+": sidebar lists every type without any factory",listed==total);
    Check(t+": every type begins production without a factory",begun==total);
    Check(t+": every type completes",done==total);
    Check(t+": every type is placed or exits",placed==total);
}
static void Perks(const char* tag)
{
    std::string t(tag);auto p=PlayerPtr;auto e=HouseClass::As_Pointer(EH);
    Check(t+": AI opponent is a campaign enemy house",Campaign_Enemy_House(e));
    Quiet();Clear();Frame=100;
    p->Power=0;p->Drain=1000;p->AI();Check(t+": unlimited power reserve like the campaign",p->Power>=1000000&&p->Power_Fraction()>=1);
    e->Power=0;e->Drain=1000;e->AI();Check(t+": AI opponent keeps normal power",e->Power==0);
    auto obelisk=new BuildingClass(STRUCT_OBELISK,PH);Check(t+": place Obelisk",Put(obelisk,Center()));
    auto agt=new BuildingClass(STRUCT_ATOWER,PH);Check(t+": place Advanced Guard Tower",Put(agt,XY_Cell(Cell_X(Center())+4,Cell_Y(Center()))));
    auto sam=new BuildingClass(STRUCT_SAM,PH);Check(t+": place SAM",Put(sam,XY_Cell(Cell_X(Center())-4,Cell_Y(Center()))));
    auto enemyObelisk=new BuildingClass(STRUCT_OBELISK,EH);Check(t+": place enemy Obelisk",Put(enemyObelisk,XY_Cell(Cell_X(Center()),Cell_Y(Center())+5)));
    std::printf("RANGES %s obelisk=%d agt=%d sam=%d enemyObelisk=%d\n",tag,obelisk->Weapon_Range(0),agt->Weapon_Range(0),sam->Weapon_Range(0),enemyObelisk->Weapon_Range(0));
    Check(t+": Obelisk range doubled like the campaign",obelisk->Weapon_Range(0)==3840);
    Check(t+": Advanced Guard Tower range tripled like the campaign",agt->Weapon_Range(0)==4992);
    Check(t+": SAM ground range twenty cells like the campaign",sam->Weapon_Range(0)==20*ICON_LEPTON_W);
    Check(t+": SAM ground conversion active",Campaign_SAM_Ground(sam));
    Check(t+": defenses target buildings like the campaign",Campaign_Defense_Targets_Buildings(obelisk)&&Campaign_Defense_Targets_Buildings(agt));
    Check(t+": enemy Obelisk keeps normal range",enemyObelisk->Weapon_Range(0)==1920);
    auto tank=new UnitClass(UNIT_MTANK,PH);Check(t+": place damaged tank",Put(tank,XY_Cell(Cell_X(Center())-8,Cell_Y(Center())-6)));
    tank->Assign_Mission(MISSION_SLEEP);tank->Commence();tank->Strength=20;p->Credits=0;p->Tiberium=0;auto id=tank->As_Target();
    Check(t+": player repair perk applies",Campaign_Player_Repair(tank));
    for(int tick=0;tick<45;++tick){++Frame;Logic.AI();Quiet();}
    auto after=As_Techno(id);std::printf("HEAL %s before=20 after=%d\n",tag,after?int(after->Strength):-1);
    Check(t+": mobile unit regenerates without funds like the campaign",after&&after->Strength>20);
    auto etank=new UnitClass(UNIT_MTANK,EH);Check(t+": place enemy tank",Put(etank,XY_Cell(Cell_X(Center())+8,Cell_Y(Center())-6)));
    Check(t+": enemy gets no player repair perk",!Campaign_Player_Repair(etank));
    bool was=Campaign_Waves_Enabled();Campaign_Waves_Toggle();Check(t+": enemy reinforcement toggle works like the campaign",Campaign_Waves_Enabled()!=was);Campaign_Waves_Toggle();
}
static void Soak(const char* tag,const std::string& dir)
{
    std::string t(tag);
    Check(t+": restart skirmish for soak",Start_Skirmish(PlayerPtr&&PlayerPtr->ActLike==HOUSE_BAD?HOUSE_BAD:HOUSE_GOOD));
    for(int tick=0;tick<TICKS_PER_SECOND*120;++tick){++Frame;Logic.AI();}
    std::printf("SOAK %s frame=%d units=%d infantry=%d buildings=%d aircraft=%d\n",tag,Frame,Units.Count(),Infantry.Count(),Buildings.Count(),Aircraft.Count());
    Check(t+": two minutes of full skirmish logic with campaign systems",GameToPlay==GAME_SKIRMISH);
    Check(t+": AI opponent stays a campaign enemy through live play",Campaign_Enemy_House(HouseClass::As_Pointer(EH)));
    Check(t+": save skirmish",Save_Game((dir+"/skirmish.sav").c_str(),"SKIRMISH PARITY"));
    Check(t+": reload skirmish",Load_Game((dir+"/skirmish.sav").c_str()));
    Check(t+": reloaded skirmish keeps skirmish mode",GameToPlay==GAME_SKIRMISH);
    Check(t+": reloaded skirmish keeps all-tech",Campaign_All_Tech(PlayerPtr));
    PlayerPtr->Power=0;PlayerPtr->Drain=1000;PlayerPtr->AI();Check(t+": reloaded skirmish keeps power reserve",PlayerPtr->Power>=1000000);
}
static void Network(const char* tag)
{
    std::string t(tag);GameToPlay=GAME_INTERNET;
    Check(t+": network multiplayer gets no all-tech",!Campaign_All_Tech(PlayerPtr));
    Check(t+": network multiplayer gets no local perks",!Campaign_Local_Player(PlayerPtr));
    GameToPlay=GAME_SKIRMISH;
}
bool Generate_Mission_Starts(const char* directory)
{
    std::string dir(directory);
    for(auto side:{HOUSE_GOOD,HOUSE_BAD}){
        const char* tag=side==HOUSE_GOOD?"GDI skirmish":"Nod skirmish";
        int missionCatalog=Mission_Catalog(side);Check(std::string(tag)+": mission catalog read",missionCatalog>0);
        Check(std::string(tag)+": start real skirmish",Start_Skirmish(side));
        Production(tag,missionCatalog);
        Check(std::string(tag)+": restart skirmish for perks",Start_Skirmish(side));
        Perks(tag);
        Network(tag);
        Soak(tag,dir);
    }
    std::printf("TOTAL FAILURES %d\n",failures);return failures==0;
}
