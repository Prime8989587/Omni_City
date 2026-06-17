// ============================================================================
//  OMNI_VERSE v5.0  —  A Living Civilization Simulation
//  Single-file C++17 + Raylib build.  Windows (w64devkit) target, 1280x720.
//
//  Architecture preserved from v4.0:
//    - Agents with vitals, 16 traits, memory, relationships, roles
//    - A0: the invisible regulator (NOT an agent) shaping birth-role probability
//    - Ecological loops (oxygen / food / water / energy), seasons, weather
//    - Four screens: Menu, Globe, Settings, Game
//
//  See BUILD.md for the exact build command.  No external assets — everything
//  is drawn procedurally with DrawRectangle / DrawPixel.
// ============================================================================

#include "raylib.h"

#include <vector>
#include <unordered_map>
#include <string>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <algorithm>

// ===== SECTION 9 — CONSTANTS & CONFIG =======================================
static const int   SCREEN_W = 1280;
static const int   SCREEN_H = 720;

static const int   TILE_PX     = 16;     // base tile pixel size at zoom 1.0
static const int   CHUNK_SIZE  = 20;     // tiles per chunk edge

static const int   SIM_DECISION_STAGGER = 4;     // only 1/4 of agents think per tick
static const int   MAX_MEMORY  = 20;
static const int   MAX_LOG      = 60;

static const int   DAY          = 640;
static const int   YEAR         = 12000;
static const int   SEASON_LEN   = YEAR / 4;       // 3000 ticks
static const int   PREGNANCY    = 9000;
static const int   HUNGER_INT   = 200;
static const int   THIRST_INT   = 100;
static const int   WORK_CYCLE   = 80;
static const int   BIRTH_COOLDOWN = 12000;
static const int   EVENT_INT    = 960;
static const int   HOUSING_CHECK = 640;
static const int   OXYGEN_CYCLE = 128;
static const int   ENERGY_REGEN = 64;
static const int   CLEANUP      = 500;            // compaction interval
static const int   SOCIAL_CHECK = 80;
static const int   MEMORY_DECAY_INT = 3000;
static const int   CHUNK_REBUILD_INT = 200;
static const int   A0_INTERVAL  = 500;

static const int   DEFAULT_POPULATION = 1000;
static const int   MAX_POPULATION     = 100000;
static const int   DEFAULT_WORLDSIZE  = 500;

static const float PIf  = 3.14159265358979f;
static const float TAUf = 6.28318530717958f;

// ===== SECTION — SMALL MATH / RNG HELPERS ===================================
template<class T> static inline T clampv(T v, T lo, T hi){ return v < lo ? lo : (v > hi ? hi : v); }
static inline float clampf(float v, float lo, float hi){ return v < lo ? lo : (v > hi ? hi : v); }
static inline int   imin(int a,int b){ return a<b?a:b; }
static inline int   imax(int a,int b){ return a>b?a:b; }

// Deterministic xorshift32 RNG — keeps the world reproducible per seed.
static uint32_t g_rngState = 0x1234567u;
static inline void  rngSeed(uint32_t s){ g_rngState = s ? s : 1u; }
static inline uint32_t rngNext(){
    uint32_t x = g_rngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rngState = x; return x;
}
static inline float rndf(){ return (rngNext() >> 8) * (1.0f / 16777216.0f); }      // [0,1)
static inline float rndr(float a, float b){ return a + (b - a) * rndf(); }
static inline int   rndi(int a, int b){ return a + (int)(rndf() * (b - a + 1)); }   // inclusive

// ===== SECTION 6.1 — COLOR PALETTE & HELPERS ================================
static inline Color C(int r,int g,int b,int a=255){
    return Color{ (unsigned char)clampv(r,0,255),(unsigned char)clampv(g,0,255),
                  (unsigned char)clampv(b,0,255),(unsigned char)clampv(a,0,255) };
}
static inline Color mulC(Color c, float f){ return C((int)(c.r*f),(int)(c.g*f),(int)(c.b*f), c.a); }
static inline Color mixC(Color a, Color b, float t){
    return C((int)(a.r+(b.r-a.r)*t),(int)(a.g+(b.g-a.g)*t),(int)(a.b+(b.b-a.b)*t),(int)(a.a+(b.a-a.a)*t));
}

static const Color ACCENT       = C(43,255,136,255);   // Omni green — the color of Life
static const Color ACCENT_DIM   = C(43,255,136,80);
static const Color ACCENT_GLOW  = C(43,255,136,30);
static const Color PANEL_BG     = C(6,14,6,230);
static const Color PANEL_BG2    = C(10,20,10,200);
static const Color PANEL_BORDER = C(43,255,136,50);
static const Color TEXT_BRIGHT  = C(210,235,210,255);
static const Color TEXT_DIM     = C(180,210,180,130);
static const Color TEXT_LABEL   = C(150,190,150,160);
static const Color BG_SPACE     = C(2,2,8,255);

// ===== SECTION — ENUMS ======================================================
enum Role     { ROLE_CIVILIAN=0, ROLE_WORKER, ROLE_CRIMINAL, ROLE_POLICE, ROLE_HEALER, ROLE_COUNT };
enum TileType { T_GRASS=0, T_WATER, T_FOREST, T_MOUNTAIN, T_SAND, T_ROAD, T_HOUSE, T_PATH, T_COUNT };
enum Season   { SPRING=0, SUMMER, AUTUMN, WINTER };
enum Climate  { CLIM_TEMPERATE=0, CLIM_TROPICAL, CLIM_COLD, CLIM_ARID };
enum ScreenID { SCR_MENU=0, SCR_GLOBE, SCR_SETTINGS, SCR_GAME };

static const Color ROLE_COLORS[ROLE_COUNT] = {
    C(68,221,102),   // civilian — soft green
    C(204,136,51),   // worker   — orange
    C(238,51,51),    // criminal — red
    C(51,136,255),   // police   — blue
    C(238,221,51),   // healer   — yellow
};
static const char* ROLE_NAMES[ROLE_COUNT] = { "CIVILIAN","WORKER","CRIMINAL","POLICE","HEALER" };
static const char* SEASON_NAMES[4]        = { "SPRING","SUMMER","AUTUMN","WINTER" };

// ===== SECTION 8.2 — TRAITS (16 dimensions) =================================
struct Traits {
    // Personality
    float kindness, aggression, honesty, curiosity, loyalty, calmness, bravery, sensitivity;
    // Mental / skills
    float intelligence, diligence, efficiency, creativity;
    // Physical
    float strength, endurance, speed, resilience;
};
static Traits randomTraits(){
    Traits t;
    float* f = &t.kindness;
    for(int i=0;i<16;i++) f[i] = rndr(25,80);
    return t;
}
// Inheritance: average of parents + small noise, with rare strong mutation.
static Traits inheritTraits(const Traits& A, const Traits& B){
    Traits t; const float* a = &A.kindness; const float* b = &B.kindness; float* o = &t.kindness;
    for(int i=0;i<16;i++){
        float v = (a[i] + b[i]) * 0.5f + rndr(-10,10);
        if(rndf() < 0.02f) v += rndr(-20,20);          // 2% mutation
        o[i] = clampf(v, 0.0f, 100.0f);
    }
    return t;
}

// ===== SECTION 8.3 — MEMORY & RELATIONSHIPS =================================
struct Relationship { float trust=0; float friendship=0; };
struct MemEntry     { int agentID; float effect; int tick; };
struct Memory {
    std::vector<MemEntry> entries;
    std::vector<int> knownCriminals;
    std::vector<int> knownHelpers;
    int lastInteractionTick = -1;
};

// ===== SECTION 8.1 — AGENT ==================================================
struct Agent {
    int   id = -1;
    float posX = 0, posY = 0;          // continuous world position (tile units)
    int   x = 0, y = 0;                // integer tile the agent occupies
    int   homeX = 0, homeY = 0, homeID = -1;

    // Vitals
    float health=100, energy=100, hunger=0, thirst=0, fatigue=0, stress=20, oxygen=100;

    // Movement
    float moveProgress=0, moveSpeed=0.06f;
    int   targetX=0, targetY=0;
    int   moveTimer=0;

    float age=20;                      // years
    Role  role=ROLE_CIVILIAN;
    Role  futureRole=ROLE_CIVILIAN;    // assigned at birth by A0, applied at 18
    int   gender=0;                    // 0 = male, 1 = female

    bool  alive=true, sleeping=false, arrested=false;
    int   arrestTimer=0;
    float crimeScore=0, reputation=0;  // reputation -100..100

    int   partnerID=-1, motherID=-1, fatherID=-1;
    std::vector<int> children;
    int   birthCooldown=0, pregnancyTimer=0;

    std::string firstName, lastName, name;
    Traits traits;

    int   chunkID=-1, chunkSlot=-1;
    int   simPhase=0;

    int   currentTargetID=-1;
    float targetScore=0;
    int   nearbyCount=0;

    std::unordered_map<int,Relationship> relationships;
    Memory memory;

    float inventoryFood=0, inventoryWater=0;
};

// ===== SECTION 2.6 — HOUSES (O(1) lookup by id) =============================
struct House {
    int id=-1, x=0, y=0;
    int capacity=4;
    std::vector<int> occupants;        // agent ids
};

// ===== SECTION 8.9 — REGIONS ================================================
struct Region {
    const char* name;
    Climate clim;
    float lat, lon;                    // 0..1 for globe placement
};
static Region g_regions[8] = {
    { "Aurelion", CLIM_TEMPERATE, 0.42f, 0.10f },
    { "Thalassa", CLIM_TROPICAL,  0.55f, 0.30f },
    { "Nordeth",  CLIM_COLD,      0.18f, 0.50f },
    { "Solvar",   CLIM_ARID,      0.60f, 0.66f },
    { "Meridian", CLIM_TEMPERATE, 0.48f, 0.82f },
    { "Kardun",   CLIM_TEMPERATE, 0.35f, 0.40f },
    { "Virelia",  CLIM_COLD,      0.80f, 0.20f },
    { "Lysara",   CLIM_TROPICAL,  0.50f, 0.95f },
};
static const Color CLIMATE_COLORS[4] = {
    C(68,180,80), C(255,180,40), C(100,160,220), C(220,160,60)
};
static const char* CLIMATE_NAMES[4] = { "TEMPERATE","TROPICAL","COLD","ARID" };

// ===== SECTION — TILE & WORLD STATE =========================================
struct Tile { uint8_t type=T_GRASS; uint8_t variant=0; float resource=0; float water=0; };

struct LogEntry { int tick; std::string msg; Color color; };

// ----- global world / sim state --------------------------------------------
static std::vector<Agent>  g_agents;
static std::unordered_map<int,int> g_idToIndex;     // agent id -> vector index
static std::vector<Tile>   g_tiles;
static int  g_worldSize = DEFAULT_WORLDSIZE;
static int  g_chunksX = 0, g_chunksY = 0;
static std::vector<std::vector<int>> g_chunks;      // chunkID -> agent indices
static std::unordered_map<int,House> g_houses;

static long long g_tick = 0;
static int  g_nextAgentID = 0;
static int  g_nextHouseID = 0;
static std::vector<int> g_a0Pool;                   // recycled ids (R4: nothing wasted)

static bool g_simRunning = true;
static int  g_timeScale  = 1;                        // 1 / 2 / 4 / 8
static float g_simAccum  = 0;

// configuration (set on Settings screen, applied on launch)
static int  g_cfgPopulation = DEFAULT_POPULATION;
static int  g_cfgWorldSize  = DEFAULT_WORLDSIZE;
static bool g_cfgRain       = true;
static bool g_cfgNight      = true;
static bool g_cfgClouds     = true;
static int  g_selectedRegion = -1;
static int  g_activeRegion   = 0;

// ecology / global resource pools (abstract 0..1000 availability)
static float g_food=600, g_water=600, g_oxygen=800, g_energy=600;
static int   g_forestCount=0;
static float g_humidity=0;
static bool  g_raining=false;
static int   g_rainTimer=0;
static float g_temperature=18;

// counts
static int g_alive=0;
static int g_roleCounts[ROLE_COUNT] = {0,0,0,0,0};
static int g_houseCount=0;
// death-cause tally: 0 thirst, 1 starvation, 2 suffocation, 3 exhaustion, 4 age, 5 killed
static long long g_deathCause[6] = {0,0,0,0,0,0};

// A0 birth-role probability ratios
static float g_a0Ratios[ROLE_COUNT] = { 0.47f, 0.28f, 0.05f, 0.08f, 0.12f };

// logging
static std::vector<LogEntry> g_log;

// UI selection state
static int  g_selAgentID = -1;
static int  g_selTileX = -1, g_selTileY = -1;
static bool g_debug = false;
static int  g_lastVisibleAgents = 0;

// ===== SECTION — CAMERA (view) ==============================================
struct View {
    float cx, cy;     // world-pixel coordinate displayed at screen centre
    float zoom;
    void worldToScreen(float wx, float wy, int& sx, int& sy) const {
        sx = (int)((wx - cx) * zoom + SCREEN_W * 0.5f);
        sy = (int)((wy - cy) * zoom + SCREEN_H * 0.5f);
    }
    // visible tile bounds (inclusive), clamped to the world
    void visibleBounds(int& x0,int& y0,int& x1,int& y1) const {
        float halfW = (SCREEN_W * 0.5f) / zoom;
        float halfH = (SCREEN_H * 0.5f) / zoom;
        x0 = (int)((cx - halfW) / TILE_PX) - 1;
        y0 = (int)((cy - halfH) / TILE_PX) - 1;
        x1 = (int)((cx + halfW) / TILE_PX) + 1;
        y1 = (int)((cy + halfH) / TILE_PX) + 1;
        x0 = imax(0,x0); y0 = imax(0,y0);
        x1 = imin(g_worldSize-1,x1); y1 = imin(g_worldSize-1,y1);
    }
};
static View g_cam = { 0,0,1.0f };

// ===== SECTION 12 — NAMES DATABASE ==========================================
static const char* NAMES_M[] = {
    "Chris","Michael","Anthony","Daniel","Nathan","Alex","Ethan","Marcus","David","Lucas",
    "James","Samuel","Ben","Jayden","Omar","Diego","Xavier","Leo","Mateo","Kai",
    "Finn","Ravi","Jaden","Elias","Cyrus","Dorian","Soren","Zane","Isaac","Aaron" };
static const char* NAMES_F[] = {
    "Angela","Roxanne","Jessica","Sophia","Olivia","Emma","Isabella","Mia","Camila","Aaliyah",
    "Zara","Valentina","Naomi","Jasmine","Luna","Maya","Aria","Savannah","Destiny","Lena",
    "Freya","Amara","Yuki","Cleo","Sasha","Nova","Iris","Vera","Petra","Cora" };
static const char* NAMES_S[] = {
    "Stone","Walker","Martinez","Johnson","Carter","Rivera","Bennett","Sullivan","Morris","Young",
    "Parker","Collins","Hayes","Diaz","Chen","Reeves","Brooks","Kim","Santos","Khan",
    "Okafor","Petrov","Nakamura","Andersen","Osei","Ferreira","Vasquez","Dubois","Tanaka","Russo" };

// ===== SECTION — VALUE NOISE & fBm ==========================================
static inline float hash2(int x, int y, int seed){
    // unsigned arithmetic — wraparound is well-defined (no signed overflow UB)
    uint32_t h = (uint32_t)x*374761393u + (uint32_t)y*668265263u + (uint32_t)seed*362437u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / 16777215.0f;
}
static inline float smooth(float t){ return t*t*(3-2*t); }
static float valueNoise(float x, float y, int seed){
    int xi=(int)floorf(x), yi=(int)floorf(y);
    float xf=x-xi, yf=y-yi;
    float v00=hash2(xi,  yi,  seed), v10=hash2(xi+1,yi,  seed);
    float v01=hash2(xi,  yi+1,seed), v11=hash2(xi+1,yi+1,seed);
    float sx=smooth(xf), sy=smooth(yf);
    return v00 + (v10-v00)*sx + (v01-v00)*sy + (v00-v10-v01+v11)*sx*sy;
}
static float fbm(float x, float y, int octaves, int seed){
    float sum=0, amp=0.5f, freq=1.0f, norm=0;
    for(int o=0;o<octaves;o++){
        sum  += valueNoise(x*freq, y*freq, seed+o*131) * amp;
        norm += amp; amp *= 0.5f; freq *= 2.0f;
    }
    return sum / norm;
}

// ===== SECTION — LOGGING ====================================================
static void addLog(const std::string& msg, Color color){
    LogEntry e; e.tick=(int)g_tick; e.msg=msg; e.color=color;
    g_log.push_back(e);
    if((int)g_log.size() > MAX_LOG) g_log.erase(g_log.begin());
}

// ===== SECTION — CHUNK SPATIAL INDEX (R2: neighbors check neighbors) ========
static inline int chunkOf(int tx, int ty){ return (ty/CHUNK_SIZE)*g_chunksX + (tx/CHUNK_SIZE); }

static void chunkAdd(int idx){
    Agent& a = g_agents[idx];
    int cid = chunkOf(a.x, a.y);
    a.chunkID = cid;
    a.chunkSlot = (int)g_chunks[cid].size();
    g_chunks[cid].push_back(idx);
}
static void chunkRemove(int idx){
    Agent& a = g_agents[idx];
    if(a.chunkID < 0) return;
    std::vector<int>& v = g_chunks[a.chunkID];
    int slot = a.chunkSlot;
    int last = v.back();
    v[slot] = last;
    g_agents[last].chunkSlot = slot;
    v.pop_back();
    a.chunkID = -1; a.chunkSlot = -1;
}
// Incremental O(1) move when an agent crosses into a new chunk.
static void chunkUpdate(int idx){
    Agent& a = g_agents[idx];
    int cid = chunkOf(a.x, a.y);
    if(cid == a.chunkID) return;
    chunkRemove(idx);
    a.chunkID = cid;
    a.chunkSlot = (int)g_chunks[cid].size();
    g_chunks[cid].push_back(idx);
}
static void chunksRebuild(){
    for(auto& v : g_chunks) v.clear();
    for(int i=0;i<(int)g_agents.size();++i)
        if(g_agents[i].alive){ g_agents[i].chunkID=-1; g_agents[i].chunkSlot=-1; chunkAdd(i); }
}

// id -> index lookup (rebuilt on compaction; updated incrementally on birth)
static void rebuildIndex(){
    g_idToIndex.clear();
    g_idToIndex.reserve(g_agents.size()*2);
    for(int i=0;i<(int)g_agents.size();++i)
        if(g_agents[i].alive) g_idToIndex[g_agents[i].id] = i;
}
static inline Agent* agentById(int id){
    if(id < 0) return nullptr;
    auto it = g_idToIndex.find(id);
    if(it == g_idToIndex.end()) return nullptr;
    Agent& a = g_agents[it->second];
    return a.alive ? &a : nullptr;
}

// ===== SECTION 2.1 — COMPACTION (every CLEANUP ticks) =======================
static void compactAgents(){
    int n = (int)g_agents.size();
    int w = 0;
    for(int r=0;r<n;r++){
        if(g_agents[r].alive){
            if(w!=r) g_agents[w] = std::move(g_agents[r]);
            w++;
        }
    }
    g_agents.resize(w);
    rebuildIndex();
    chunksRebuild();
}

// ===== SECTION — WORLD GENERATION ===========================================
static inline Tile& tileAt(int x,int y){ return g_tiles[y*g_worldSize + x]; }
static inline bool inWorld(int x,int y){ return x>=0 && y>=0 && x<g_worldSize && y<g_worldSize; }

static bool tileWalkable(TileType t){ return t!=T_WATER && t!=T_MOUNTAIN; }

static void generateWorld(int seed){
    Climate clim = g_regions[g_activeRegion].clim;
    float seaLevel=0.40f, mountLevel=0.74f, forestMoist=0.55f, sandMoist=0.30f;
    switch(clim){
        case CLIM_TROPICAL:  seaLevel=0.46f; forestMoist=0.45f; break;
        case CLIM_COLD:      seaLevel=0.38f; mountLevel=0.66f; break;
        case CLIM_ARID:      seaLevel=0.34f; forestMoist=0.70f; sandMoist=0.45f; break;
        default: break;
    }

    g_worldSize = g_cfgWorldSize;
    g_tiles.assign((size_t)g_worldSize*g_worldSize, Tile{});
    g_chunksX = (g_worldSize + CHUNK_SIZE - 1)/CHUNK_SIZE;
    g_chunksY = g_chunksX;
    g_chunks.assign((size_t)g_chunksX*g_chunksY, std::vector<int>());

    g_forestCount = 0;
    float nf = 0.012f;     // noise frequency
    for(int y=0;y<g_worldSize;y++){
        for(int x=0;x<g_worldSize;x++){
            float e = fbm(x*nf, y*nf, 5, seed);
            float m = fbm((x+1000)*nf*1.3f, (y+1000)*nf*1.3f, 4, seed+99);
            Tile& tl = tileAt(x,y);
            tl.variant = (uint8_t)rndi(0,3);
            if(e < seaLevel){
                tl.type = T_WATER; tl.water = 100; tl.resource = 0;
            } else if(e > mountLevel){
                tl.type = T_MOUNTAIN; tl.resource = 0;
            } else if(e < seaLevel+0.05f && m < sandMoist){
                tl.type = T_SAND; tl.resource = 5;
            } else if(m > forestMoist){
                tl.type = T_FOREST; tl.resource = rndr(60,100); g_forestCount++;
            } else {
                tl.type = T_GRASS; tl.resource = rndr(20,50);
            }
        }
    }

    // Houses — scatter on grass, count scaled to target population.
    g_houses.clear();
    g_nextHouseID = 0;
    int targetHouses = imax(8, g_cfgPopulation/3);
    int placed=0, attempts=0, maxAttempts=targetHouses*40;
    while(placed<targetHouses && attempts<maxAttempts){
        attempts++;
        int x = rndi(2,g_worldSize-3), y = rndi(2,g_worldSize-3);
        Tile& tl = tileAt(x,y);
        if(tl.type!=T_GRASS) continue;
        tl.type = T_HOUSE;
        House h; h.id=g_nextHouseID++; h.x=x; h.y=y; h.capacity=rndi(3,6);
        g_houses[h.id]=h;
        // lay a little path around the house for visual texture
        for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++){
            if(dx==0&&dy==0) continue;
            if(inWorld(x+dx,y+dy)){
                Tile& t2 = tileAt(x+dx,y+dy);
                if(t2.type==T_GRASS && rndf()<0.4f) t2.type=T_PATH;
            }
        }
        placed++;
    }
    g_houseCount = (int)g_houses.size();
}

// ===== SECTION — NAME / AGENT CONSTRUCTION ==================================
static void assignName(Agent& a){
    if(a.gender==0) a.firstName = NAMES_M[rndi(0,29)];
    else            a.firstName = NAMES_F[rndi(0,29)];
    a.lastName = NAMES_S[rndi(0,29)];
    a.name = a.firstName + " " + a.lastName;
}
static int freshID(){
    if(!g_a0Pool.empty()){ int id=g_a0Pool.back(); g_a0Pool.pop_back(); return id; } // R4 recycle
    return g_nextAgentID++;
}

// A0 chooses a newborn's eventual role from the current probability ratios.
static Role a0SelectRole(){
    float sum=0; for(int i=0;i<ROLE_COUNT;i++) sum += g_a0Ratios[i];
    float r = rndf()*sum, acc=0;
    for(int i=0;i<ROLE_COUNT;i++){ acc += g_a0Ratios[i]; if(r<=acc) return (Role)i; }
    return ROLE_CIVILIAN;
}

static House* findHomeForNew(){
    // pick a house with free space; otherwise any house.
    if(g_houses.empty()) return nullptr;
    for(int tries=0;tries<12;tries++){
        int hid = rndi(0,g_nextHouseID-1);
        auto it = g_houses.find(hid);
        if(it!=g_houses.end() && (int)it->second.occupants.size() < it->second.capacity)
            return &it->second;
    }
    auto it = g_houses.begin(); std::advance(it, rndi(0,(int)g_houses.size()-1));
    return &it->second;
}

static void spawnInitialAgents(){
    g_agents.clear();
    g_agents.reserve(g_cfgPopulation + 256);
    g_nextAgentID = 0; g_a0Pool.clear();

    int N = g_cfgPopulation;
    for(int i=0;i<N;i++){
        Agent a;
        a.id = freshID();
        a.gender = rndi(0,1);
        assignName(a);
        a.age = rndr(1, 60);
        a.traits = randomTraits();
        a.simPhase = i & 3;
        a.health=rndr(70,100); a.energy=rndr(60,100);
        a.hunger=rndr(0,40); a.thirst=rndr(0,40); a.stress=rndr(5,35); a.oxygen=100;
        a.moveSpeed = 0.04f + a.traits.speed/100.0f*0.06f;

        // role: adults get role by A0 ratios; children carry a futureRole.
        a.futureRole = a0SelectRole();
        a.role = (a.age >= 18) ? a.futureRole : ROLE_CIVILIAN;

        House* h = findHomeForNew();
        if(h){
            a.homeID=h->id; a.homeX=h->x; a.homeY=h->y;
            a.x = clampv(h->x + rndi(-2,2), 0, g_worldSize-1);
            a.y = clampv(h->y + rndi(-2,2), 0, g_worldSize-1);
            h->occupants.push_back(a.id);
        } else {
            a.x = rndi(0,g_worldSize-1); a.y = rndi(0,g_worldSize-1);
        }
        a.posX=a.x; a.posY=a.y; a.targetX=a.x; a.targetY=a.y;
        g_agents.push_back(a);
    }
    rebuildIndex();
    chunksRebuild();
}

// ===== SECTION — RESET / NEW SIMULATION =====================================
static void recountPopulation();   // defined in the simulation-step section

static void resetSimulation(bool newSeed){
    static uint32_t baseSeed = 20260616u;
    if(newSeed) baseSeed = (uint32_t)(baseSeed*1103515245u + 12345u);
    rngSeed(baseSeed + (uint32_t)g_activeRegion*7919u);

    g_tick=0; g_simAccum=0; g_simRunning=true;
    g_food=600; g_water=600; g_oxygen=800; g_energy=600;
    g_humidity=0; g_raining=false; g_rainTimer=0;
    for(int i=0;i<ROLE_COUNT;i++) g_a0Ratios[i] = (float[]){0.47f,0.28f,0.05f,0.08f,0.12f}[i];
    g_log.clear();
    g_selAgentID=-1; g_selTileX=-1; g_selTileY=-1;

    generateWorld((int)(baseSeed & 0x7fffffff));
    spawnInitialAgents();
    recountPopulation();             // counts valid from tick 0 (HUD + throttle)

    // centre camera on the world
    g_cam.cx = g_worldSize*TILE_PX*0.5f;
    g_cam.cy = g_worldSize*TILE_PX*0.5f;
    g_cam.zoom = 1.4f;

    addLog("Simulation initialized in " + std::string(g_regions[g_activeRegion].name), ACCENT);
}

// ===== SECTION — TIME / SEASON / WEATHER ====================================
static inline int  seasonIndex(){ return (int)((g_tick / SEASON_LEN) % 4); }
static inline int  timeOfDay(){ return (int)(g_tick % DAY); }
static inline float dayFraction(){ return timeOfDay() / (float)DAY; }     // 0..1
static inline float sunLight(){
    // peak at midday, zero at night.
    float l = sinf(dayFraction()*PIf);
    return clampf(l,0.0f,1.0f);
}
static inline bool isNightNow(){ return sunLight() < 0.22f; }

static void seasonMultipliers(float& growth, float& rainMul, float& oxyMul, float& tempBase){
    switch(seasonIndex()){
        case SPRING: growth=1.3f; rainMul=1.2f; oxyMul=1.2f; tempBase=14; break;
        case SUMMER: growth=1.1f; rainMul=0.7f; oxyMul=1.1f; tempBase=28; break;
        case AUTUMN: growth=0.8f; rainMul=1.0f; oxyMul=0.9f; tempBase=12; break;
        default:     growth=0.3f; rainMul=0.4f; oxyMul=0.6f; tempBase=-2; break; // winter
    }
}

// ===== SECTION 8.6 — ECOLOGICAL SYSTEMS =====================================
static void ecologyUpdate(){
    float growth, rainMul, oxyMul, tempBase;
    seasonMultipliers(growth, rainMul, oxyMul, tempBase);

    // region temperature offset
    switch(g_regions[g_activeRegion].clim){
        case CLIM_TROPICAL: tempBase += 8; break;
        case CLIM_COLD:     tempBase -= 10; break;
        case CLIM_ARID:     tempBase += 5; break;
        default: break;
    }
    float dayTemp = tempBase + sunLight()*8.0f - (isNightNow()?4.0f:0.0f);
    g_temperature += (dayTemp - g_temperature)*0.02f;

    // ---- Oxygen: forests breathe, population consumes (R0 ecological loop) ----
    float oxyProd = g_forestCount * 0.00018f * oxyMul;
    float oxyCons = g_alive * 0.00040f;
    g_oxygen = clampf(g_oxygen + (oxyProd - oxyCons), 0.0f, 1000.0f);

    // ---- Energy: sunlight charges the grid, night drains it ----
    g_energy = clampf(g_energy + (sunLight()*0.15f - 0.05f) - g_alive*0.00002f, 0.0f, 1000.0f);

    // ---- Water: rain refills, population drinks ----
    g_humidity += rainMul * 0.06f;
    if(!g_raining && g_humidity > 60 && rndf() < 0.01f){
        g_raining = true; g_rainTimer = rndi(300,900);
        addLog("Rain begins to fall", C(120,170,230,255));
    }
    if(g_raining){
        g_water = clampf(g_water + 0.25f*rainMul, 0.0f, 1000.0f);
        g_humidity -= 0.15f;
        if(--g_rainTimer <= 0){ g_raining=false; g_humidity=clampf(g_humidity,0,40); }
    }
    g_water = clampf(g_water - g_alive*0.00010f, 0.0f, 1000.0f);

    // ---- Plant growth: forests regrow resources by season; rain accelerates ----
    if(g_tick % 64 == 0){
        // sample-update a slice of forest tiles for performance
        int span = (int)g_tiles.size();
        int start = (int)((g_tick/64) * 4096) % imax(1,span);
        for(int k=0;k<4096 && start+k<span;k++){
            Tile& tl = g_tiles[start+k];
            if(tl.type==T_FOREST){
                float boost = growth*(g_raining?1.5f:1.0f)*0.6f;
                tl.resource = clampf(tl.resource + boost, 0.0f, 100.0f);
            }
        }
    }

    // ---- Food decays slowly; workers add to it elsewhere ----
    g_food = clampf(g_food - g_alive*0.00012f, 0.0f, 2000.0f);
}

// ===== SECTION 8.5 — A0 EVALUATOR (the sacred regulator) ====================
// A0 is NOT an agent.  It is the boundary condition (R1) — it lives "outside
// Structure" and reshapes the probability of which role a newborn becomes,
// keeping the civilization in balance from above.
static void a0Evaluate(){
    if(g_alive <= 0) return;
    float workerPct   = g_roleCounts[ROLE_WORKER]   / (float)g_alive;
    float criminalPct = g_roleCounts[ROLE_CRIMINAL] / (float)g_alive;
    float policePct   = g_roleCounts[ROLE_POLICE]   / (float)g_alive;
    float healerPct   = g_roleCounts[ROLE_HEALER]   / (float)g_alive;

    // Need more workers if production is thin.
    if(workerPct < 0.15f) g_a0Ratios[ROLE_WORKER]   = clampf(g_a0Ratios[ROLE_WORKER]+0.02f, 0.1f, 0.5f);
    else if(workerPct > 0.35f) g_a0Ratios[ROLE_WORKER] = clampf(g_a0Ratios[ROLE_WORKER]-0.01f, 0.1f, 0.5f);

    // Crime rising → raise police probability.
    if(criminalPct > 0.08f) g_a0Ratios[ROLE_POLICE] = clampf(g_a0Ratios[ROLE_POLICE]+0.02f, 0.05f, 0.3f);
    else if(policePct > 0.15f) g_a0Ratios[ROLE_POLICE] = clampf(g_a0Ratios[ROLE_POLICE]-0.01f, 0.05f, 0.3f);

    // Sickness pressure handled by healers — keep a floor.
    if(healerPct < 0.06f) g_a0Ratios[ROLE_HEALER] = clampf(g_a0Ratios[ROLE_HEALER]+0.01f, 0.05f, 0.25f);

    // Suppress criminal birth-probability if crime is already high.
    g_a0Ratios[ROLE_CRIMINAL] = criminalPct > 0.10f ? 0.03f : 0.06f;

    // Civilians absorb the remainder.
    float other = g_a0Ratios[ROLE_WORKER]+g_a0Ratios[ROLE_POLICE]+g_a0Ratios[ROLE_HEALER]+g_a0Ratios[ROLE_CRIMINAL];
    g_a0Ratios[ROLE_CIVILIAN] = clampf(1.0f-other, 0.2f, 0.7f);
}

// ===== SECTION 8.4 — IMPORTANCE MODEL =======================================
// Scans neighbour chunks (R2) and scores who matters most to this agent.
static float memEffectFor(const Agent& a, int otherID){
    for(const auto& m : a.memory.entries) if(m.agentID==otherID) return m.effect;
    return 0;
}
static bool knownCriminal(const Agent& a, int id){
    for(int c : a.memory.knownCriminals){ if(c==id) return true; }
    return false;
}

static int computeImportance(Agent& a){
    int bestID=-1; float bestScore=-1e9f; int nearby=0;
    int cx=a.x/CHUNK_SIZE, cy=a.y/CHUNK_SIZE;
    for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++){
        int ccx=cx+dx, ccy=cy+dy;
        if(ccx<0||ccy<0||ccx>=g_chunksX||ccy>=g_chunksY) continue;
        const std::vector<int>& cell = g_chunks[ccy*g_chunksX+ccx];
        for(int idx : cell){
            Agent& b = g_agents[idx];
            if(!b.alive || b.id==a.id) continue;
            int mdist = abs(b.x-a.x) + abs(b.y-a.y);
            if(mdist > 12) continue;
            nearby++;
            float score = 0;

            auto rit = a.relationships.find(b.id);
            if(rit != a.relationships.end())
                score += rit->second.trust*0.5f + rit->second.friendship*0.3f;

            if(b.id == a.partnerID) score += 50;

            if(a.hunger>60 && b.inventoryFood>0) score += 40;
            if(a.thirst>60 && b.inventoryWater>0) score += 40;
            if(a.health<60 && b.role==ROLE_HEALER) score += 60;

            if(a.role==ROLE_POLICE && b.role==ROLE_CRIMINAL) score += 80;
            if(a.role==ROLE_HEALER && b.health<60)           score += 70;
            if(a.role==ROLE_CRIMINAL && b.role==ROLE_CIVILIAN) score += 25;

            score += 30.0f / (mdist + 1);

            float me = memEffectFor(a, b.id);
            if(me > 0) score += me;
            else if(me < 0) score += (-me) * 1.2f;            // threats also draw attention
            if(knownCriminal(a, b.id)) score += 35;

            if(score > bestScore){ bestScore=score; bestID=b.id; }
        }
    }
    a.nearbyCount = nearby;
    a.currentTargetID = bestID;
    a.targetScore = (bestID>=0) ? bestScore : 0;
    return bestID;
}

// ===== SECTION 8.10 — DECISION (where to go this thought-cycle) =============
static void setTarget(Agent& a, int tx, int ty){
    a.targetX = clampv(tx,0,g_worldSize-1);
    a.targetY = clampv(ty,0,g_worldSize-1);
}
static void wander(Agent& a){
    setTarget(a, a.x + rndi(-6,6), a.y + rndi(-6,6));
}

static void agentDecision(Agent& a){
    if(a.arrested){ setTarget(a, a.x, a.y); return; }

    // Sleep at home during night when tired.
    if(isNightNow() && (a.fatigue>55 || a.energy<35)){
        setTarget(a, a.homeX, a.homeY);
        if(abs(a.x-a.homeX)<=1 && abs(a.y-a.homeY)<=1){ a.sleeping=true; return; }
    }
    if(a.sleeping){
        if(!isNightNow() || a.energy>85){ a.sleeping=false; }
        else return;
    }

    int target = computeImportance(a);
    Agent* tgt = (target>=0) ? agentById(target) : nullptr;

    // Strong vital needs override social pulls.
    if(a.hunger>75 || a.thirst>75){
        if(tgt && ((a.hunger>75 && tgt->inventoryFood>0) || (a.thirst>75 && tgt->inventoryWater>0)))
            setTarget(a, tgt->x, tgt->y);
        else setTarget(a, a.homeX, a.homeY);
        return;
    }

    switch(a.role){
        case ROLE_POLICE:
            if(tgt && tgt->role==ROLE_CRIMINAL){ setTarget(a, tgt->x, tgt->y); return; }
            break;
        case ROLE_HEALER:
            if(tgt && tgt->health<60){ setTarget(a, tgt->x, tgt->y); return; }
            break;
        case ROLE_CRIMINAL:
            // flee if police is the nearest important agent
            if(tgt && tgt->role==ROLE_POLICE){ setTarget(a, a.x-(tgt->x-a.x), a.y-(tgt->y-a.y)); return; }
            if(tgt && tgt->role==ROLE_CIVILIAN){ setTarget(a, tgt->x, tgt->y); return; }
            break;
        case ROLE_WORKER:
            // head out to gather / work near forests and water
            if(a.moveTimer<=0){ setTarget(a, a.x + rndi(-10,10), a.y + rndi(-10,10)); a.moveTimer=WORK_CYCLE; }
            return;
        default: break;
    }

    // Civilian / fallback: flee criminals, drift toward a friend, else wander home.
    if(tgt && (tgt->role==ROLE_CRIMINAL || knownCriminal(a, tgt->id))){
        setTarget(a, a.x-(tgt->x-a.x), a.y-(tgt->y-a.y));   // run the other way
        a.stress = clampf(a.stress+1,0,100);
        return;
    }
    if(tgt && a.targetScore>40){ setTarget(a, tgt->x, tgt->y); return; }
    if(rndf()<0.4f) setTarget(a, a.homeX+rndi(-4,4), a.homeY+rndi(-4,4));
    else wander(a);
}

// ===== SECTION — MOVEMENT (every tick, smooth) ==============================
static void agentMove(int idx){
    Agent& a = g_agents[idx];
    if(a.arrested || a.sleeping) return;
    if(a.moveTimer>0) a.moveTimer--;

    float dx = a.targetX - a.posX;
    float dy = a.targetY - a.posY;
    float d  = sqrtf(dx*dx + dy*dy);
    if(d < 0.05f){ a.moveProgress = 0; return; }

    float spd = a.moveSpeed * (a.energy>20 ? 1.0f : 0.5f);
    float nx = a.posX + (dx/d)*spd;
    float ny = a.posY + (dy/d)*spd;

    // block water/mountains — step around by holding position if blocked
    int tx = clampv((int)(nx+0.5f),0,g_worldSize-1);
    int ty = clampv((int)(ny+0.5f),0,g_worldSize-1);
    if(tileWalkable((TileType)tileAt(tx,ty).type)){
        a.posX=nx; a.posY=ny;
    } else {
        // pick a fresh nearby target to avoid sticking on obstacles
        setTarget(a, a.x+rndi(-4,4), a.y+rndi(-4,4));
    }
    a.moveProgress = clampf(1.0f - d/12.0f, 0.0f, 1.0f);

    int ntx = clampv((int)(a.posX+0.5f),0,g_worldSize-1);
    int nty = clampv((int)(a.posY+0.5f),0,g_worldSize-1);
    if(ntx!=a.x || nty!=a.y){ a.x=ntx; a.y=nty; chunkUpdate(idx); }
}

// ===== SECTION — SOCIAL INTERACTIONS (when adjacent) ========================
static void addMemory(Agent& a, int otherID, float effect){
    for(auto& m : a.memory.entries) if(m.agentID==otherID){ m.effect+=effect; m.tick=(int)g_tick; a.memory.lastInteractionTick=(int)g_tick; return; }
    if((int)a.memory.entries.size() >= MAX_MEMORY) a.memory.entries.erase(a.memory.entries.begin());
    a.memory.entries.push_back({otherID, effect, (int)g_tick});
    a.memory.lastInteractionTick=(int)g_tick;
}
static void noteCriminal(Agent& a, int id){
    for(int c:a.memory.knownCriminals) if(c==id) return;
    if((int)a.memory.knownCriminals.size()>=10) a.memory.knownCriminals.erase(a.memory.knownCriminals.begin());
    a.memory.knownCriminals.push_back(id);
}
static void noteHelper(Agent& a, int id){
    for(int c:a.memory.knownHelpers) if(c==id) return;
    if((int)a.memory.knownHelpers.size()>=10) a.memory.knownHelpers.erase(a.memory.knownHelpers.begin());
    a.memory.knownHelpers.push_back(id);
}

// forward decls (defined in the vitals/birth section)
static void queueBirth(Agent& mom, Agent& dad);
static void recycleAgent(Agent& a);

static void agentSocial(int idx){
    Agent& a = g_agents[idx];
    if(a.arrested || a.sleeping) return;
    if(a.currentTargetID < 0) return;
    Agent* tp = agentById(a.currentTargetID);
    if(!tp) return;
    Agent& b = *tp;
    int mdist = abs(a.x-b.x) + abs(a.y-b.y);
    if(mdist > 1) return;

    switch(a.role){
        case ROLE_POLICE:
            if(b.role==ROLE_CRIMINAL && !b.arrested){
                b.arrested=true; b.arrestTimer=rndi(60,120); b.sleeping=false;
                a.reputation = clampf(a.reputation+2,-100,100);
                addLog(a.firstName+" arrested "+b.firstName, ROLE_COLORS[ROLE_POLICE]);
            }
            break;
        case ROLE_HEALER:
            if(b.health<60 && a.energy>15){
                float heal = clampf(20.0f, 0, 100-b.health);
                b.health += heal; a.energy -= 8; b.stress=clampf(b.stress-10,0,100);
                addMemory(b, a.id, +12); noteHelper(b, a.id);
                a.reputation = clampf(a.reputation+1,-100,100);
            }
            break;
        case ROLE_CRIMINAL:
            // strike occasionally, not every cycle — a mugging, not an execution
            if(b.role!=ROLE_POLICE && b.role!=ROLE_CRIMINAL && rndf()<0.25f){
                float dmg = rndr(2,5);
                b.health -= dmg; b.stress=clampf(b.stress+25,0,100);
                a.crimeScore += 5; a.reputation = clampf(a.reputation-3,-100,100);
                addMemory(b, a.id, -25); noteCriminal(b, a.id);
                if(b.health<=0){
                    b.alive=false;
                    auto bit=g_idToIndex.find(b.id);
                    if(bit!=g_idToIndex.end()) chunkRemove(bit->second);
                    recycleAgent(b); g_deathCause[5]++;
                    addLog(b.firstName+" was killed by "+a.firstName, C(255,80,80,255));
                }
                // flee the scene rather than camping the victim to death
                setTarget(a, a.x+rndi(-7,7), a.y+rndi(-7,7));
                a.currentTargetID=-1;
            }
            break;
        case ROLE_WORKER: // workers ignore socializing while productive
            break;
        default:
            // Civilians: build relationship and possibly partner.
            if(b.role==ROLE_CRIMINAL){ a.stress=clampf(a.stress+8,0,100); noteCriminal(a,b.id); break; }
            {
                Relationship& r = a.relationships[b.id];
                r.trust      = clampf(r.trust + a.traits.kindness*0.02f, -100, 100);
                r.friendship = clampf(r.friendship + 1.0f, -100, 100);
                addMemory(a, b.id, +3);
                a.stress = clampf(a.stress-2, 0, 100);

                // Partner formation (compatible, unattached, fertile, calm).
                if(a.partnerID<0 && b.partnerID<0 && a.gender!=b.gender &&
                   a.age>=18 && b.age>=18 && a.stress<60 && r.friendship>3 && rndf()<0.15f){
                    a.partnerID=b.id; b.partnerID=a.id;
                    addLog(a.firstName+" & "+b.firstName+" became partners", C(255,160,200,255));
                }
            }
            break;
    }
}

// ===== SECTION 8.7 — VITALS, AGING, DEATH, BIRTH ============================
static void recycleAgent(Agent& a){
    g_a0Pool.push_back(a.id);                       // R4: dying recycles the id
    if(a.partnerID>=0){ Agent* p=agentById(a.partnerID); if(p) p->partnerID=-1; }
    if(a.homeID>=0){
        auto it=g_houses.find(a.homeID);
        if(it!=g_houses.end()){
            auto& occ=it->second.occupants;
            occ.erase(std::remove(occ.begin(),occ.end(),a.id),occ.end());
        }
    }
}

static std::vector<Agent> g_pendingBirths;

static void buildChild(const Agent& mom, const Agent& dad){
    if(g_alive + (int)g_pendingBirths.size() >= MAX_POPULATION) return;
    Agent c;
    c.id = freshID();
    c.gender = rndi(0,1);
    assignName(c);
    c.age = 0;
    c.traits = inheritTraits(mom.traits, dad.traits);
    c.simPhase = c.id & 3;
    c.health=100; c.energy=100; c.hunger=20; c.thirst=20; c.stress=10; c.oxygen=100;
    c.moveSpeed = 0.04f + c.traits.speed/100.0f*0.06f;
    c.motherID = mom.id; c.fatherID = dad.id;
    c.futureRole = a0SelectRole();                  // A0 shapes destiny at birth
    c.role = ROLE_CIVILIAN;
    c.homeID=mom.homeID; c.homeX=mom.homeX; c.homeY=mom.homeY;
    c.x=mom.x; c.y=mom.y; c.posX=mom.posX; c.posY=mom.posY;
    c.targetX=c.x; c.targetY=c.y;
    g_pendingBirths.push_back(c);
}

static void queueBirth(Agent& mom, Agent& dad){ buildChild(mom, dad); }

// Per-tick vitals + aging.  cause-of-death handled here.
static void agentVitals(int idx){
    Agent& a = g_agents[idx];
    float oldAge = a.age;
    a.age += 1.0f / YEAR;

    // ----- needs accumulate (thirst a touch faster than hunger) -----
    a.hunger = clampf(a.hunger + 100.0f/HUNGER_INT*0.5f, 0, 120);   // ~0.25/tick
    a.thirst = clampf(a.thirst + 100.0f/THIRST_INT*0.3f, 0, 120);   // ~0.30/tick
    if(a.sleeping){
        a.energy  = clampf(a.energy + 0.6f, 0, 100);
        a.fatigue = clampf(a.fatigue - 0.8f, 0, 100);
    } else {
        // daylight is restorative (positive at midday), night slowly drains —
        // the cycle keeps a healthy agent's energy in a stable band.
        a.energy  = clampf(a.energy - 0.02f + sunLight()*0.05f, -20, 100);
        a.fatigue = clampf(a.fatigue + 0.04f, 0, 100);
    }
    a.stress = clampf(a.stress - 0.02f, 0, 100);
    // individual oxygen tracks the global atmosphere
    float oxyTarget = clampf(g_oxygen/8.0f, 0, 100);
    a.oxygen += (oxyTarget - a.oxygen)*0.05f;

    // ----- eating / drinking from global pools -----
    if(a.hunger>60 && g_food>1){ float eat=imin(1, (int)g_food); g_food-=eat*1.0f; a.hunger=clampf(a.hunger-35,0,120); }
    if(a.thirst>60 && g_water>1){ g_water-=1.0f; a.thirst=clampf(a.thirst-35,0,120); }

    // ----- workers produce into the pools (food + water in balance) -----
    if(a.role==ROLE_WORKER && a.energy>10 && (g_tick % WORK_CYCLE)==(a.id % WORK_CYCLE)){
        Tile& t = tileAt(a.x,a.y);
        float yield = 10.0f + a.traits.diligence*0.08f;
        g_food  = clampf(g_food + yield, 0, 2000);
        g_water = clampf(g_water + yield, 0, 1000);
        a.energy -= 4;
        if(t.type==T_FOREST && t.resource>10){ t.resource-=4; } // light harvesting
    }

    // ----- health drains (the six deaths) -----
    const char* cause=nullptr; int cidx=-1;
    if(a.thirst>85){ a.health -= 0.25f; cause="thirst";      cidx=0; }
    if(a.hunger>85){ a.health -= 0.25f; cause="starvation";  cidx=1; }
    if(a.oxygen<20){ a.health -= 0.30f; cause="suffocation"; cidx=2; }
    if(a.energy<0){  a.health -= 0.15f; cause="exhaustion";  cidx=3; }
    // recover when healthy
    if(a.hunger<60 && a.thirst<60 && a.oxygen>40 && a.energy>20 && a.health<100)
        a.health = clampf(a.health + 0.06f, 0, 100);

    if(a.health<=0){
        a.alive=false;
        chunkRemove(idx);                 // drop from spatial index immediately
        recycleAgent(a);
        if(cidx>=0) g_deathCause[cidx]++;
        addLog(a.firstName+" died of "+(cause?cause:"weakness"), C(160,160,170,255));
        return;
    }

    // ----- birthday processing: role transition + age-death roll -----
    if((int)a.age > (int)oldAge){
        if((int)a.age==18 && a.role==ROLE_CIVILIAN) a.role = a.futureRole;  // A0 destiny applied
        if(a.age>55){
            float p = 0.05f + (a.age-56.0f)*0.04f;
            if(rndf() < clampf(p,0,0.95f)){
                a.alive=false; chunkRemove(idx); recycleAgent(a); g_deathCause[4]++;
                addLog(a.firstName+" passed away at "+std::to_string((int)a.age), C(150,150,160,255));
                return;
            }
        }
    }

    // ----- arrest countdown -----
    if(a.arrested){
        if(--a.arrestTimer<=0){
            a.arrested=false; a.crimeScore=clampf(a.crimeScore-10,0,1e9f);
            // released with a grudge against authority
        }
    }

    // ----- reproduction -----
    if(a.birthCooldown>0) a.birthCooldown--;
    if(a.pregnancyTimer>0){
        if(--a.pregnancyTimer<=0){
            Agent* dad = agentById(a.partnerID);
            if(dad){ buildChild(a, *dad); a.birthCooldown=BIRTH_COOLDOWN; a.children.push_back(-1); }
        }
    } else if(a.gender==1 && a.partnerID>=0 && a.birthCooldown<=0 &&
              a.age>=18 && a.age<45 && a.health>50 && a.stress<65 &&
              g_food>50 && rndf()<0.006f){
        Agent* p=agentById(a.partnerID);
        if(p && abs(p->x-a.x)+abs(p->y-a.y) < 8) a.pregnancyTimer=PREGNANCY;
    }
}

// ===== SECTION 8.8 — EVENTS =================================================
static void triggerEvent(){
    int e = rndi(0,6);
    switch(e){
        case 0: g_food=clampf(g_food+400,0,2000); addLog("EVENT: Good harvest — food surges", ACCENT); break;
        case 1: g_temperature+=10; g_water=clampf(g_water-150,0,1000); addLog("EVENT: Heatwave grips the land", C(255,140,60,255)); break;
        case 2: for(int i=0;i<(int)g_agents.size();i++) if(g_agents[i].alive) g_agents[i].traits.efficiency=clampf(g_agents[i].traits.efficiency+5,0,100);
                addLog("EVENT: Innovation boost — efficiency rises", C(120,200,255,255)); break;
        case 3: g_temperature-=12; addLog("EVENT: Cold snap descends", C(150,200,255,255)); break;
        case 4: g_humidity=clampf(g_humidity-20,0,100); addLog("EVENT: Calm winds settle", TEXT_DIM); break;
        case 5: // Solar Flare
            g_energy=clampf(g_energy+500,0,1000);
            for(int i=0;i<(int)g_agents.size();i++) if(g_agents[i].alive) g_agents[i].stress=clampf(g_agents[i].stress+10,0,100);
            addLog("EVENT: Solar Flare — energy +500, stress rises", C(255,220,90,255)); break;
        default: { // Epidemic
            int hit=0;
            for(int i=0;i<(int)g_agents.size();i++) if(g_agents[i].alive && rndf()<0.05f){ g_agents[i].health=clampf(g_agents[i].health-20,0,100); hit++; }
            addLog("EVENT: Epidemic — "+std::to_string(hit)+" fall ill", C(200,90,200,255));
        } break;
    }
}

// ===== SECTION 2 — STEP THE SIMULATION ONE TICK =============================
static void recountPopulation(){
    g_alive=0; for(int i=0;i<ROLE_COUNT;i++) g_roleCounts[i]=0;
    for(const Agent& a : g_agents) if(a.alive){ g_alive++; g_roleCounts[a.role]++; }
}

static void stepSim(){
    g_tick++;

    ecologyUpdate();
    if(g_tick % EVENT_INT == 0) triggerEvent();

    int n = (int)g_agents.size();
    for(int i=0;i<n;i++){
        Agent& a = g_agents[i];
        if(!a.alive) continue;

        agentVitals(i);
        if(!a.alive) continue;

        // 2.3 decision staggering — only a quarter think (and socialise) each tick
        if(((g_tick + a.simPhase) % SIM_DECISION_STAGGER) == 0){
            agentDecision(a);
            agentSocial(i);
        }
        agentMove(i);
    }

    // integrate the newborns
    if(!g_pendingBirths.empty()){
        for(Agent& c : g_pendingBirths){
            int idx=(int)g_agents.size();
            g_agents.push_back(std::move(c));
            g_idToIndex[g_agents[idx].id]=idx;       // incremental index update (no full rebuild)
            chunkAdd(idx);
        }
        g_pendingBirths.clear();
    }

    if(g_tick % A0_INTERVAL == 0){ recountPopulation(); a0Evaluate(); }
    if(g_tick % CHUNK_REBUILD_INT == 0) chunksRebuild();
    if(g_tick % MEMORY_DECAY_INT == 0){
        for(Agent& a : g_agents){
            if(!a.alive) continue;
            for(auto& m : a.memory.entries) m.effect*=0.9f;
            a.memory.entries.erase(
                std::remove_if(a.memory.entries.begin(),a.memory.entries.end(),
                    [](const MemEntry& m){ return fabsf(m.effect)<1.0f; }),
                a.memory.entries.end());
        }
    }
    if(g_tick % CLEANUP == 0){ compactAgents(); recountPopulation(); }
    if(g_tick % 120 == 0) recountPopulation();        // keep HUD counts fresh
}

// ============================================================================
//  RENDERING
// ============================================================================

// ===== SECTION 6.2/6.3/6.4 — UI PRIMITIVES =================================
static void drawPanel(int x,int y,int w,int h,const char* title){
    DrawRectangle(x,y,w,h,PANEL_BG);
    DrawRectangleLines(x,y,w,h,PANEL_BORDER);
    DrawRectangleLines(x+1,y+1,w-2,h-2,C(43,255,136,15));
    if(title){
        DrawRectangle(x,y,w,20,C(15,35,15,255));
        DrawText(title,x+8,y+5,12,ACCENT);
    }
    // pixel-art corner accents
    DrawRectangle(x,y,2,2,ACCENT); DrawRectangle(x+w-2,y,2,2,ACCENT);
    DrawRectangle(x,y+h-2,2,2,ACCENT); DrawRectangle(x+w-2,y+h-2,2,2,ACCENT);
}
static bool mouseIn(int x,int y,int w,int h){
    int mx=GetMouseX(), my=GetMouseY();
    return mx>=x && my>=y && mx<x+w && my<y+h;
}
static bool drawButton(int x,int y,int w,int h,const char* text,int fontSize=12){
    bool hover=mouseIn(x,y,w,h);
    Color bg = hover ? C(25,60,25,220) : C(15,30,15,200);
    Color bd = hover ? ACCENT : C(43,255,136,60);
    Color tx = hover ? ACCENT : TEXT_BRIGHT;
    if(hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) bg=C(43,255,136,40);
    DrawRectangle(x,y,w,h,bg);
    DrawRectangleLines(x,y,w,h,bd);
    if(hover) DrawRectangle(x,y,1,h,ACCENT);             // cursor-style indicator
    int tw=MeasureText(text,fontSize);
    DrawText(text,x+(w-tw)/2,y+(h-fontSize)/2,fontSize,tx);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
static void drawStatBar(int x,int y,int w,int h,float value,float maxVal,Color fill,const char* label){
    float frac = maxVal>0 ? clampf(value/maxVal,0,1) : 0;
    Color f = fill;
    if(frac<0.30f) f=C(220,60,60);
    else if(frac<0.60f) f=C(230,150,50);
    DrawRectangle(x,y,w,h,C(20,28,20,255));
    DrawRectangle(x,y,(int)(w*frac),h,f);
    DrawRectangleLines(x,y,w,h,C(43,255,136,40));
    if(label) DrawText(label,x,y-9,8,TEXT_LABEL);
    char buf[16]; snprintf(buf,sizeof(buf),"%d",(int)value);
    int tw=MeasureText(buf,8);
    DrawText(buf,x+w-tw,y-9,8,TEXT_DIM);
}

// ===== SECTION 4 — TILE RENDERING ===========================================
static void drawTile(int sx,int sy,int ts,TileType type,uint8_t variant,bool night,bool raining){
    float nf = night ? 0.45f : 1.0f;
    int sub = imax(1, ts/4);
    auto R=[&](int rx,int ry,int rw,int rh,Color c){ DrawRectangle(sx+rx,sy+ry,rw,rh,mulC(c,nf)); };

    switch(type){
        case T_GRASS: {
            Color g[3]={C(58,140,58),C(64,152,64),C(52,128,52)};
            for(int j=0;j<4;j++) for(int i=0;i<4;i++){
                int pick=(hash2(i+variant,j,7)*3); pick=clampv(pick,0,2);
                R(i*sub,j*sub,sub,sub,g[pick]);
            }
            for(int k=0;k<3;k++){ int tx=(int)(hash2(k,variant,3)*ts); int ty=(int)(hash2(k,variant,9)*ts);
                R(tx,ty,imax(1,ts/8),imax(1,ts/6),C(40,108,40)); }
        } break;
        case T_WATER: {
            Color base = night ? C(21,47,102) : C(34,102,187);
            DrawRectangle(sx,sy,ts,ts,base);
            int off=(int)((g_tick/20+variant)%4);
            Color wave=C(base.r+20,base.g+20,base.b+20,base.a);
            DrawRectangle(sx, sy+(2+off)%ts, imax(2,ts*3/4), imax(1,ts/16), wave);
            DrawRectangle(sx+ts/6, sy+(ts/2+off)%ts, imax(2,ts*3/4), imax(1,ts/16), wave);
        } break;
        case T_FOREST: {
            R(0,0,ts,ts,C(40,110,52));
            int cw=ts*3/4, cx=ts/8;
            R(cx,ts/8,cw,ts/2,C(26,92,42));
            R(cx+ts/8,ts/16,cw/2,ts/3,C(34,108,52));
            R(ts/2-imax(1,ts/16),ts*5/8,imax(2,ts/8),ts/3,C(80,50,30)); // trunk
        } break;
        case T_MOUNTAIN: {
            R(0,0,ts,ts,C(70,70,72));
            R(ts/2-2,ts/8,4,imax(2,ts/8),C(200,200,200));   // snow cap
            R(ts/2-ts/8,ts/4,ts/4,imax(2,ts/8),C(120,120,124));
            R(ts/2-ts*3/8,ts/2,ts*3/4,imax(2,ts/4),C(90,90,94));
            R(0,ts*3/4,ts,ts/4,C(106,106,108));
        } break;
        case T_SAND: {
            R(0,0,ts,ts,C(196,168,64));
            for(int k=0;k<4;k++){ int gx=(int)(hash2(k,variant,5)*ts); int gy=(int)(hash2(k+9,variant,5)*ts);
                R(gx,gy,imax(1,ts/12),imax(1,ts/12), (k&1)?C(210,184,90):C(176,148,52)); }
        } break;
        case T_ROAD: {
            R(0,0,ts,ts,C(74,74,74));
            R(ts/2-1,0,2,ts,C(100,100,80));               // centre line
            R(0,0,1,ts,C(55,55,55)); R(ts-1,0,1,ts,C(55,55,55));
        } break;
        case T_HOUSE: {
            R(0,ts/3,ts,ts*2/3,C(139,101,64));            // wall
            // brick bands
            for(int b=ts/3;b<ts;b+=imax(2,ts/6)) R(0,b,ts,1,C(110,80,52));
            // stair-step roof
            for(int r=0;r<5;r++){ int rw=ts-r*(ts/6); R(ts/2-rw/2, r*(ts/16), rw, imax(1,ts/16)+1, C(120,50,40)); }
            // windows
            Color win = night ? C(255,200,80,200) : C(255,220,120,160);
            R(ts/5,ts/2,ts/5,ts/5,win); R(ts*3/5,ts/2,ts/5,ts/5,win);
            R(ts*2/5,ts*2/3,ts/5,ts/3,C(70,40,25));       // door
        } break;
        default: { // PATH
            R(0,0,ts,ts,C(122,106,69));
            R(ts/4,0,ts/2,ts,C(140,122,84));              // worn centre
            for(int k=0;k<3;k++){ int px=(int)(hash2(k,variant,2)*ts); int py=(int)(hash2(k+3,variant,2)*ts);
                R(px,py,imax(1,ts/14),imax(1,ts/14),C(120,120,120)); }
        } break;
    }
}

// ===== SECTION 3 — AGENT SPRITE =============================================
// Base 8x8 humanoid skeleton; colour indices:
//  0=transparent 1=skin 2=hair/hat 3=body(role) 4=legs 5=accent
static const uint8_t SPRITE_BASE[8][8] = {
    {0,0,1,1,1,1,0,0},
    {0,0,2,1,1,2,0,0},
    {0,0,1,1,1,1,0,0},
    {0,3,3,3,3,3,3,0},
    {0,3,3,3,3,3,3,0},
    {0,4,3,4,4,3,4,0},
    {0,4,0,4,4,0,4,0},
    {4,0,0,4,4,0,0,4},
};
static void drawAgentSprite(int px,int py,int s,Role role,bool sleeping,bool arrested,bool selected,bool night){
    float nf = night ? 0.6f : 1.0f;
    Color skin = C(240,200,160);
    Color legs = C(45,45,60);
    Color body = ROLE_COLORS[role];
    Color hair;
    switch(role){
        case ROLE_WORKER:   hair=C(60,40,28); break;
        case ROLE_CRIMINAL: hair=C(20,20,20); break;
        case ROLE_POLICE:   hair=C(28,40,90); break;       // cap
        case ROLE_HEALER:   hair=C(70,55,35); body=C(235,235,235); break; // white coat
        default:            hair=C(70,48,30); break;
    }
    Color pal[6] = { C(0,0,0,0), skin, hair, body, legs, body };

    for(int y=0;y<8;y++) for(int x=0;x<8;x++){
        uint8_t idx = SPRITE_BASE[y][x];
        if(idx==0) continue;
        DrawRectangle(px+x*s, py+y*s, s, s, mulC(pal[idx], nf));
    }
    // role-specific details
    if(role==ROLE_WORKER){
        DrawRectangle(px+2*s,py+0*s,3*s,s, mulC(C(245,210,40),nf));   // hard hat
        DrawRectangle(px+2*s,py+1*s,4*s,s, mulC(C(220,185,30),nf));
    } else if(role==ROLE_POLICE){
        DrawRectangle(px+1*s,py+1*s,6*s,s, mulC(C(28,44,110),nf));    // flat cap
        DrawRectangle(px+3*s,py+4*s,s,s, mulC(C(250,220,60),nf));     // badge
    } else if(role==ROLE_HEALER){
        DrawRectangle(px+3*s,py+4*s,s,s, mulC(C(220,40,40),nf));      // red cross v
        DrawRectangle(px+2*s,py+4*s,3*s,s, mulC(C(220,40,40),nf));    // red cross h
    } else if(role==ROLE_CRIMINAL){
        DrawRectangle(px+2*s,py+2*s,s,s, mulC(C(240,240,240),nf));    // eyes
        DrawRectangle(px+5*s,py+2*s,s,s, mulC(C(240,240,240),nf));
        DrawRectangle(px+1*s,py+3*s,s,2*s, mulC(C(40,40,46),nf));     // hoodie sides
        DrawRectangle(px+6*s,py+3*s,s,2*s, mulC(C(40,40,46),nf));
    }
    // state overlays
    if(sleeping){
        DrawRectangle(px+8*s,py-1*s,s,s,C(150,170,210,200));
        DrawRectangle(px+9*s,py-2*s,s,s,C(150,170,210,200));
    }
    if(arrested){
        DrawRectangle(px+2*s,py+8*s,s,s,C(160,160,170,255));
        DrawRectangle(px+5*s,py+8*s,s,s,C(160,160,170,255));
    }
    if(selected){
        DrawRectangleLines(px-1, py-1, 8*s+2, 8*s+2, WHITE);
        DrawRectangleLines(px-2, py-2, 8*s+4, 8*s+4, ROLE_COLORS[role]);
    }
}

// choose detail level by on-screen tile size
static void drawAgent(const Agent& a, int sx, int sy, float zoom, bool night, bool selected){
    int ts = (int)(TILE_PX*zoom);
    if(zoom < 0.5f){
        int d = imax(2, ts/2);
        DrawRectangle(sx-d/2, sy-d/2, d, d, mulC(ROLE_COLORS[a.role], night?0.6f:1.0f));
        return;
    }
    int s = imax(1, (int)(TILE_PX*zoom/8));
    int px = sx - 4*s, py = sy - 4*s;
    if(zoom < 1.0f){
        // simplified 2-colour: head + body
        Color body = mulC(ROLE_COLORS[a.role], night?0.6f:1.0f);
        DrawRectangle(px+2*s,py,4*s,3*s, mulC(C(240,200,160), night?0.6f:1.0f));
        DrawRectangle(px+s,py+3*s,6*s,4*s, body);
        if(selected){ DrawRectangleLines(px-1,py-1,8*s+2,8*s+2,WHITE); }
        return;
    }
    drawAgentSprite(px, py, s, a.role, a.sleeping, a.arrested, selected, night);
    if(selected){
        const char* nm = a.firstName.c_str();
        int tw=MeasureText(nm,10);
        DrawText(nm, sx-tw/2, py-12, 10, WHITE);
    }
}

// ===== SECTION 5 — PLANET RENDERER ==========================================
static const int PMAP_W = 256, PMAP_H = 128;
static uint8_t g_planetBiome[PMAP_W*PMAP_H];
static uint8_t g_planetCloud[PMAP_W*PMAP_H];
static bool    g_planetReady=false;

struct Star { float x,y,bright,dx; int size; };
static Star g_stars[200];
static bool g_starsReady=false;

static void initStars(){
    rngSeed(8675309u);
    for(int i=0;i<200;i++){
        g_stars[i].x=rndr(0,SCREEN_W); g_stars[i].y=rndr(0,SCREEN_H);
        g_stars[i].bright=rndr(0.3f,1.0f); g_stars[i].dx=rndr(0.02f,0.18f);
        g_stars[i].size=(rndf()<0.15f)?2:1;
    }
    g_starsReady=true;
}
static void generatePlanet(){
    for(int y=0;y<PMAP_H;y++){
        float lat = (y/(float)PMAP_H);                 // 0..1
        float polar = fabsf(lat-0.5f)*2.0f;            // 0 equator .. 1 pole
        for(int x=0;x<PMAP_W;x++){
            float e = fbm(x*0.05f, y*0.05f, 5, 4242);
            float m = fbm((x+500)*0.06f, (y+500)*0.06f, 3, 909);
            uint8_t biome;
            if(polar>0.82f) biome=6;                   // ice caps
            else if(e<0.40f) biome=0;                  // deep ocean
            else if(e<0.46f) biome=1;                  // shallow sea
            else if(e>0.72f) biome=4;                  // mountain
            else if(m<0.35f) biome=5;                  // desert
            else if(m>0.60f) biome=3;                  // forest
            else biome=2;                              // grass/land
            g_planetBiome[y*PMAP_W+x]=biome;
            float c = fbm((x+200)*0.07f,(y+200)*0.07f,2,77);
            g_planetCloud[y*PMAP_W+x] = (c>0.62f)?1:0;
        }
    }
    g_planetReady=true;
}
static const Color BIOME_DAY[7] = {
    C(20,50,200), C(30,80,180), C(40,140,55), C(20,80,35),
    C(120,110,100), C(200,168,64), C(220,235,245)
};
static void drawStars(){
    if(!g_starsReady) initStars();
    for(int i=0;i<200;i++){
        Star& s=g_stars[i];
        s.x += s.dx; if(s.x>SCREEN_W) s.x-=SCREEN_W;
        float b=s.bright;
        if((g_tick%120)<2 && (i%10)==0) s.bright=clampf(s.bright+rndr(-0.1f,0.1f),0.3f,1.0f);
        Color c=C((int)(220*b),(int)(225*b),(int)(255*b),(int)(220*b));
        if(s.size==2) DrawRectangle((int)s.x,(int)s.y,2,2,c);
        else DrawPixel((int)s.x,(int)s.y,c);
    }
}
// rotation in turns [0,1)
static void drawPlanet(int cx,int cy,int R,float rotation,float cloudRot,bool showRegions){
    if(!g_planetReady) generatePlanet();
    int ps=2;
    // sun direction (from upper-right)
    float sx=0.6f, sy=-0.3f, sz=0.74f;
    for(int py=-R; py<=R; py+=ps){
        for(int px=-R; px<=R; px+=ps){
            float nx=px/(float)R, ny=py/(float)R;
            float r2=nx*nx+ny*ny;
            if(r2>1.0f) continue;
            float nz=sqrtf(1.0f-r2);
            float lat = asinf(clampf(ny,-1,1))/PIf + 0.5f;
            float lon = atan2f(nx, nz)/TAUf + 0.5f + rotation;
            lon -= floorf(lon);
            int mx = (int)(lon*PMAP_W); if(mx>=PMAP_W) mx=PMAP_W-1; if(mx<0) mx=0;
            int my = (int)(lat*PMAP_H); my=clampv(my,0,PMAP_H-1);
            uint8_t biome=g_planetBiome[my*PMAP_W+mx];
            float light = clampf(nx*sx+ny*sy+nz*sz, 0.0f, 1.0f);
            light = clampf(0.15f + 0.85f*light, 0.15f, 1.0f);
            Color col = mulC(BIOME_DAY[biome], light);

            // clouds
            if(g_cfgClouds){
                float clon = lon + cloudRot; clon-=floorf(clon);
                int cmx=(int)(clon*PMAP_W)%PMAP_W;
                if(g_planetCloud[my*PMAP_W+cmx]) col = mixC(col, C(230,240,250), 0.55f*light);
            }
            // atmosphere rim
            if(nz<0.25f){ float t=(0.25f-nz)/0.25f; col = mixC(col, C(80,140,255), t*0.5f); }
            // ocean specular
            if(biome<=1 && nz>0.9f) col = mixC(col, C(255,255,255), 0.4f);

            DrawRectangle(cx+px, cy+py, ps, ps, col);
        }
    }
    // atmosphere halo
    DrawCircleLines(cx,cy,R+2,C(80,140,255,90));

    if(showRegions){
        for(int i=0;i<8;i++){
            float la=(g_regions[i].lat-0.5f)*PIf;
            float lo=(g_regions[i].lon - rotation)*TAUf;
            float gx=cosf(la)*sinf(lo);
            float gy=sinf(la);
            float gz=cosf(la)*cosf(lo);
            if(gz<=0.0f) continue;                      // back face
            int rx=cx+(int)(gx*R), ry=cy+(int)(gy*R);
            bool sel=(i==g_selectedRegion);
            Color dc = sel?ACCENT:C(255,255,255,128);
            DrawRectangle(rx-2,ry-2,5,5,dc);
            if(gz>0.3f) DrawText(g_regions[i].name, rx+6, ry-4, 10, sel?ACCENT:C(220,235,220,180));
        }
    }
}

// ===== SECTION 6.5 — HUD ====================================================
static void drawDayNightIcon(int x,int y){
    if(isNightNow()){ DrawCircle(x+3,y+3,3,C(200,210,230,255)); DrawCircle(x+5,y+2,3,PANEL_BG); }
    else { DrawCircle(x+3,y+3,3,C(255,220,80,255)); for(int i=0;i<8;i++){ float a=i*PIf/4; DrawPixel(x+3+(int)(cosf(a)*5),y+3+(int)(sinf(a)*5),C(255,220,80,255)); } }
}
static void drawHUD(){
    int x=10,y=10,w=190,h=340;
    drawPanel(x,y,w,h,nullptr);
    DrawText("OMNI_VERSE v5.0", x+8,y+8,14,ACCENT);
    DrawText("Living World Simulation", x+8,y+24,8,TEXT_DIM);
    DrawLine(x+6,y+36,x+w-6,y+36,PANEL_BORDER);

    int cy=y+44;
    DrawText("SIM", x+8,cy,8,TEXT_LABEL); cy+=11;
    DrawText(TextFormat("tick %lld   fps %d", g_tick, GetFPS()), x+8,cy,9,TEXT_BRIGHT); cy+=11;
    DrawText(TextFormat("%s  speed %dx", SEASON_NAMES[seasonIndex()], g_timeScale), x+8,cy,9,TEXT_BRIGHT);
    drawDayNightIcon(x+w-22,cy-2); cy+=14;
    DrawLine(x+6,cy,x+w-6,cy,C(43,255,136,30)); cy+=6;

    DrawText("POPULATION", x+8,cy,8,TEXT_LABEL); cy+=11;
    DrawText(TextFormat("alive: %d", g_alive), x+8,cy,9,TEXT_BRIGHT); cy+=12;
    for(int r=0;r<ROLE_COUNT;r++){
        DrawRectangle(x+10,cy+1,7,7,ROLE_COLORS[r]);
        DrawText(TextFormat("%s %d", ROLE_NAMES[r], g_roleCounts[r]), x+22,cy,8,TEXT_DIM);
        cy+=11;
    }
    DrawLine(x+6,cy,x+w-6,cy,C(43,255,136,30)); cy+=6;

    DrawText("RESOURCES", x+8,cy,8,TEXT_LABEL); cy+=12;
    const char* rl[4]={"FOOD","WATR","OXY","ENRG"};
    float rv[4]={g_food/2000.0f, g_water/1000.0f, g_oxygen/1000.0f, g_energy/1000.0f};
    Color rc[4]={C(120,200,80),C(80,160,230),C(160,220,160),C(230,200,80)};
    for(int i=0;i<4;i++){
        int bx=x+12+i*44, bh=40, by=cy;
        DrawRectangle(bx,by,12,bh,C(20,28,20,255));
        int fh=(int)(bh*clampf(rv[i],0,1));
        DrawRectangle(bx,by+bh-fh,12,fh,rc[i]);
        DrawRectangleLines(bx,by,12,bh,C(43,255,136,40));
        DrawText(rl[i],bx-2,by+bh+2,8,TEXT_DIM);
    }
    cy+=58;
    DrawLine(x+6,cy,x+w-6,cy,C(43,255,136,30)); cy+=6;
    DrawText("WORLD", x+8,cy,8,TEXT_LABEL); cy+=11;
    DrawText(TextFormat("%s  %d C", g_regions[g_activeRegion].name, (int)g_temperature), x+8,cy,9,TEXT_BRIGHT); cy+=11;
    DrawText(g_raining ? (seasonIndex()==WINTER?"snowing":"raining") : "clear sky", x+8,cy,9,
             g_raining?C(120,170,230,255):TEXT_DIM);

    DrawText(g_simRunning?"SPACE: pause":"SPACE: resume", x+8,y+h-14,8,TEXT_DIM);
}

// ===== SECTION 6.6 — AGENT PANEL ============================================
static void drawAgentPanel(const Agent& a){
    int w=230,h=486,x=SCREEN_W-240,y=10;
    drawPanel(x,y,w,h,nullptr);
    int cx=x+10, cy=y+8;
    DrawText(a.name.c_str(), cx, cy, 14, ACCENT); cy+=18;
    DrawRectangle(cx,cy+1,7,7,ROLE_COLORS[a.role]);
    DrawText(TextFormat("%s   age %d   %s", ROLE_NAMES[a.role], (int)a.age, a.gender==0?"M":"F"), cx+12, cy, 9, TEXT_BRIGHT);
    cy+=16;

    DrawText("VITALS", cx, cy, 8, TEXT_LABEL); cy+=12;
    struct VB{ const char* l; float v; Color c; };
    VB vb[7]={ {"health",a.health,C(80,220,80)},{"energy",a.energy,C(230,200,70)},
               {"hunger",100-a.hunger,C(200,140,60)},{"thirst",100-a.thirst,C(80,170,230)},
               {"fatigue",100-a.fatigue,C(150,150,200)},{"calm",100-a.stress,C(120,200,160)},
               {"oxygen",a.oxygen,C(160,220,200)} };
    for(int i=0;i<7;i++){ drawStatBar(cx,cy+9,w-30,8,vb[i].v,100,vb[i].c,vb[i].l); cy+=20; }
    cy+=2;

    DrawText("ATTENTION", cx, cy, 8, TEXT_LABEL); cy+=11;
    if(a.currentTargetID>=0){
        const Agent* t=agentById(a.currentTargetID);
        if(t){ DrawRectangle(cx,cy+1,7,7,ROLE_COLORS[t->role]);
               DrawText(TextFormat("%s  score %d", t->firstName.c_str(),(int)a.targetScore), cx+12,cy,9,TEXT_BRIGHT); }
    } else DrawText("(none)",cx,cy,9,TEXT_DIM);
    cy+=11; DrawText(TextFormat("nearby: %d", a.nearbyCount), cx,cy,9,TEXT_DIM); cy+=14;

    DrawText("FAMILY", cx, cy, 8, TEXT_LABEL); cy+=11;
    const Agent* mo=agentById(a.motherID); const Agent* fa=agentById(a.fatherID); const Agent* pa=agentById(a.partnerID);
    DrawText(TextFormat("mother: %s", mo?mo->firstName.c_str():"-"), cx,cy,9,TEXT_DIM); cy+=10;
    DrawText(TextFormat("father: %s", fa?fa->firstName.c_str():"-"), cx,cy,9,TEXT_DIM); cy+=10;
    DrawText(TextFormat("partner: %s", pa?pa->firstName.c_str():"-"), cx,cy,9,TEXT_DIM); cy+=10;
    DrawText(TextFormat("children: %d", (int)a.children.size()), cx,cy,9,TEXT_DIM); cy+=14;

    DrawText("TRAITS", cx, cy, 8, TEXT_LABEL); cy+=11;
    struct TB{ const char* l; float v; };
    TB tb[4]={ {"kind",a.traits.kindness},{"aggr",a.traits.aggression},{"brave",a.traits.bravery},{"speed",a.traits.speed} };
    for(int i=0;i<4;i++){ drawStatBar(cx,cy+8,w-30,6,tb[i].v,100,ACCENT,tb[i].l); cy+=17; }
    cy+=2;

    DrawText("STATUS", cx, cy, 8, TEXT_LABEL); cy+=11;
    const char* st = a.arrested?"ARRESTED":(a.sleeping?"SLEEPING":"ACTIVE");
    Color sc = a.arrested?C(230,80,80):(a.sleeping?C(150,170,210):ACCENT);
    DrawText(st, cx, cy, 10, sc); cy+=13;
    // reputation bar (-100..100)
    float rf=(a.reputation+100)/200.0f;
    DrawRectangle(cx,cy,w-30,8,C(20,28,20,255));
    DrawRectangle(cx,cy,(int)((w-30)*rf),8, mixC(C(220,60,60),C(80,220,80),rf));
    DrawRectangleLines(cx,cy,w-30,8,C(43,255,136,40));
    DrawText("reputation",cx,cy-9,8,TEXT_LABEL); cy+=16;

    DrawText("MEMORY", cx, cy, 8, TEXT_LABEL); cy+=11;
    DrawText(TextFormat("criminals known: %d", (int)a.memory.knownCriminals.size()), cx,cy,8,TEXT_DIM); cy+=10;
    DrawText(TextFormat("helpers known: %d", (int)a.memory.knownHelpers.size()), cx,cy,8,TEXT_DIM); cy+=10;
    DrawText(TextFormat("last interaction: t%d", a.memory.lastInteractionTick), cx,cy,8,TEXT_DIM);
}

// ===== SECTION 6.7 — TILE PANEL =============================================
static const char* TILE_NAMES[T_COUNT]={ "GRASS","WATER","FOREST","MOUNTAIN","SAND","ROAD","HOUSE","PATH" };
static void drawTilePanel(int tx,int ty){
    int w=200,h=220,x=SCREEN_W-240,y=10;
    drawPanel(x,y,w,h,nullptr);
    Tile& t=tileAt(tx,ty);
    int cx=x+10, cy=y+10;
    DrawText(TILE_NAMES[t.type], cx,cy,14,ACCENT); cy+=20;
    bool walk=tileWalkable((TileType)t.type);
    DrawText(walk?"WALKABLE":"BLOCKED", cx,cy,10, walk?ACCENT:C(230,80,80)); cy+=18;
    DrawText(TextFormat("position: %d, %d", tx,ty), cx,cy,9,TEXT_DIM); cy+=14;
    DrawText("resource", cx,cy,8,TEXT_LABEL);
    drawStatBar(cx,cy+9,w-30,8,t.resource,100,C(120,200,80),nullptr); cy+=24;
    DrawText("water", cx,cy,8,TEXT_LABEL);
    drawStatBar(cx,cy+9,w-30,8,t.water,100,C(80,170,230),nullptr); cy+=24;
    int cnt=0; int cid=chunkOf(tx,ty);
    for(int idx:g_chunks[cid]){ if(g_agents[idx].alive && g_agents[idx].x==tx && g_agents[idx].y==ty) cnt++; }
    DrawText(TextFormat("agents here: %d", cnt), cx,cy,9,TEXT_BRIGHT); cy+=16;
    if(t.type==T_HOUSE){
        // find the house
        for(auto& kv:g_houses){ if(kv.second.x==tx && kv.second.y==ty){
            House& hh=kv.second;
            DrawText(TextFormat("house #%d", hh.id), cx,cy,9,TEXT_DIM); cy+=12;
            DrawText("occupancy", cx,cy,8,TEXT_LABEL);
            drawStatBar(cx,cy+9,w-30,8,(float)hh.occupants.size(),(float)hh.capacity,ACCENT,nullptr);
            break;
        }}
    }
}

// ===== SECTION 6.8 — LOG BAR ================================================
static void drawLogBar(){
    int w=SCREEN_W-20, h=90, x=10, y=SCREEN_H-100;
    drawPanel(x,y,w,h,"EVENT LOG");
    int n=(int)g_log.size();
    int shown=imin(6,n);
    for(int i=0;i<shown;i++){
        const LogEntry& e=g_log[n-shown+i];
        int ry=y+24+i*11;
        if(i&1) DrawRectangle(x+4,ry-1,w-8,11,C(255,255,255,6));
        int alpha = (g_tick-e.tick>2000)?128:255;
        DrawText(TextFormat("[t%d]", e.tick), x+8, ry, 9, C(TEXT_DIM.r,TEXT_DIM.g,TEXT_DIM.b,alpha/2));
        DrawText(e.msg.c_str(), x+64, ry, 9, C(e.color.r,e.color.g,e.color.b,alpha));
    }
}

// ===== SECTION 6.9 — MINIMAP ================================================
static void drawMinimap(){
    int w=170,h=170,x=SCREEN_W-180,y=SCREEN_H-180;
    drawPanel(x,y,w,h,"MINIMAP");
    int mx=x+6,my=y+24;
    int mw=w-12,mh=h-44;
    // sample the world to fit
    int step = imax(1, g_worldSize/mw);
    for(int j=0;j<mh;j++){
        int wy=j*step; if(wy>=g_worldSize) break;
        for(int i=0;i<mw;i++){
            int wx=i*step; if(wx>=g_worldSize) break;
            Tile& t=tileAt(wx,wy);
            Color c;
            switch(t.type){
                case T_WATER: c=C(34,80,160); break;
                case T_FOREST:c=C(26,92,42); break;
                case T_MOUNTAIN:c=C(110,110,114); break;
                case T_SAND:  c=C(196,168,64); break;
                case T_HOUSE: c=C(160,90,60); break;
                default:      c=C(58,120,58); break;
            }
            DrawPixel(mx+i,my+j,c);
        }
    }
    // agents (strided when crowded)
    int stride = g_alive>2000 ? 3 : 1;
    for(int i=0;i<(int)g_agents.size();i+=stride){
        const Agent& a=g_agents[i]; if(!a.alive) continue;
        int px=mx + a.x/step, py=my + a.y/step;
        if(px>=mx && py>=my && px<mx+mw && py<my+mh) DrawPixel(px,py,ROLE_COLORS[a.role]);
    }
    // camera viewport
    int vx0,vy0,vx1,vy1; g_cam.visibleBounds(vx0,vy0,vx1,vy1);
    DrawRectangleLines(mx+vx0/step, my+vy0/step, (vx1-vx0)/step, (vy1-vy0)/step, ACCENT);
    DrawText(TextFormat("pop %d", g_alive), x+6, y+h-14, 9, TEXT_DIM);
}

// ===== SECTION 11 — DEBUG OVERLAY ===========================================
static void drawDebug(){
    int w=420,h=58,x=(SCREEN_W-w)/2,y=4;
    DrawRectangle(x,y,w,h,C(0,0,0,200));
    DrawRectangleLines(x,y,w,h,ACCENT);
    DrawText(TextFormat("FPS:%d  Tick:%lld  Alive:%d  Chunks:%d", GetFPS(), g_tick, g_alive, (int)g_chunks.size()), x+8,y+6,10,ACCENT);
    DrawText(TextFormat("Vis agents:%d  Houses:%d  Vec:%d", g_lastVisibleAgents, g_houseCount, (int)g_agents.size()), x+8,y+22,10,TEXT_BRIGHT);
    float tot=g_alive>0?g_alive:1;
    DrawText(TextFormat("A0  W:%.0f%% P:%.0f%% C:%.0f%% Ci:%.0f%%",
        g_roleCounts[ROLE_WORKER]/tot*100, g_roleCounts[ROLE_POLICE]/tot*100,
        g_roleCounts[ROLE_CRIMINAL]/tot*100, g_roleCounts[ROLE_CIVILIAN]/tot*100), x+8,y+38,10,TEXT_DIM);
}

// ===== SECTION 7.4 — GAME SCREEN RENDER =====================================
static void renderGame(){
    ClearBackground(C(20,30,24,255));
    bool night = g_cfgNight && isNightNow();

    int x0,y0,x1,y1; g_cam.visibleBounds(x0,y0,x1,y1);
    int ts = imax(1,(int)(TILE_PX*g_cam.zoom));

    // tiles (frustum culled)
    for(int ty=y0;ty<=y1;ty++){
        for(int tx=x0;tx<=x1;tx++){
            int sx,sy; g_cam.worldToScreen(tx*TILE_PX, ty*TILE_PX, sx, sy);
            Tile& t=tileAt(tx,ty);
            drawTile(sx,sy,ts,(TileType)t.type,t.variant,night,g_raining);
        }
    }
    // night overlay over terrain (houses still glow through their windows)
    if(night) DrawRectangle(0,0,SCREEN_W,SCREEN_H,C(0,0,20,90));

    // agents (chunk culled)
    int cx0=imax(0,x0/CHUNK_SIZE), cy0=imax(0,y0/CHUNK_SIZE);
    int cx1=imin(g_chunksX-1,x1/CHUNK_SIZE), cy1=imin(g_chunksY-1,y1/CHUNK_SIZE);
    int visible=0;
    const Agent* selA=nullptr;
    for(int cyc=cy0;cyc<=cy1;cyc++) for(int cxc=cx0;cxc<=cx1;cxc++){
        for(int idx : g_chunks[cyc*g_chunksX+cxc]){
            const Agent& a=g_agents[idx]; if(!a.alive) continue;
            int sx,sy; g_cam.worldToScreen(a.posX*TILE_PX+TILE_PX*0.5f, a.posY*TILE_PX+TILE_PX*0.5f, sx, sy);
            if(sx<-16||sy<-16||sx>SCREEN_W+16||sy>SCREEN_H+16) continue;
            bool sel=(a.id==g_selAgentID);
            if(sel) selA=&a;
            drawAgent(a, sx, sy, g_cam.zoom, night, sel);
            visible++;
        }
    }
    g_lastVisibleAgents=visible;

    // weather overlay
    if(g_raining){
        if(seasonIndex()==WINTER){
            DrawRectangle(0,0,SCREEN_W,SCREEN_H,C(180,190,210,12));
            for(int i=0;i<20;i++){ int rx=rndi(0,SCREEN_W), ry=rndi(0,SCREEN_H); DrawRectangle(rx,ry,2,2,C(240,240,255,90)); }
        } else {
            DrawRectangle(0,0,SCREEN_W,SCREEN_H,C(100,140,200,15));
            for(int i=0;i<60;i++){ int rx=rndi(0,SCREEN_W), ry=rndi(0,SCREEN_H); DrawLine(rx,ry,rx-2,ry+10,C(150,180,220,45)); }
        }
    }

    // UI
    drawHUD();
    drawLogBar();
    drawMinimap();
    if(selA) drawAgentPanel(*selA);
    else if(g_selTileX>=0) drawTilePanel(g_selTileX,g_selTileY);

    if(!g_simRunning){
        const char* p="PAUSED"; int tw=MeasureText(p,40);
        DrawText(p,(SCREEN_W-tw)/2,SCREEN_H/2-60,40,ACCENT);
        const char* h="SPACE to resume"; int hw=MeasureText(h,14);
        DrawText(h,(SCREEN_W-hw)/2,SCREEN_H/2-14,14,TEXT_DIM);
        DrawRectangle(SCREEN_W/2-10,8,5,16,ACCENT); DrawRectangle(SCREEN_W/2+5,8,5,16,ACCENT);
    }
    if(g_debug) drawDebug();
}

// ===== SECTION — GAME INPUT =================================================
static void gameInput(){
    float dt=GetFrameTime();
    float pan = 600.0f*dt/g_cam.zoom;
    if(IsKeyDown(KEY_W)||IsKeyDown(KEY_UP))    g_cam.cy-=pan;
    if(IsKeyDown(KEY_S)||IsKeyDown(KEY_DOWN))  g_cam.cy+=pan;
    if(IsKeyDown(KEY_A)||IsKeyDown(KEY_LEFT))  g_cam.cx-=pan;
    if(IsKeyDown(KEY_D)||IsKeyDown(KEY_RIGHT)) g_cam.cx+=pan;

    float wheel=GetMouseWheelMove();
    if(wheel!=0) g_cam.zoom=clampf(g_cam.zoom*(1.0f+wheel*0.12f),0.25f,4.0f);
    if(IsKeyDown(KEY_EQUAL)||IsKeyDown(KEY_KP_ADD))      g_cam.zoom=clampf(g_cam.zoom*1.02f,0.25f,4.0f);
    if(IsKeyDown(KEY_MINUS)||IsKeyDown(KEY_KP_SUBTRACT)) g_cam.zoom=clampf(g_cam.zoom*0.98f,0.25f,4.0f);

    if(IsKeyPressed(KEY_SPACE)) g_simRunning=!g_simRunning;
    if(IsKeyPressed(KEY_R)) resetSimulation(false);
    if(IsKeyPressed(KEY_F1)) g_debug=!g_debug;
    if(IsKeyPressed(KEY_T)){ g_timeScale = g_timeScale>=8?1:g_timeScale*2; }

    // drag to pan
    static bool dragging=false; static int lastX=0,lastY=0;
    if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)){
        if(!dragging){ dragging=true; lastX=GetMouseX(); lastY=GetMouseY(); }
        else {
            int dx=GetMouseX()-lastX, dy=GetMouseY()-lastY;
            if(abs(dx)+abs(dy)>2){ g_cam.cx-=dx/g_cam.zoom; g_cam.cy-=dy/g_cam.zoom; lastX=GetMouseX(); lastY=GetMouseY(); }
        }
    } else dragging=false;

    // click to select (only when not over the HUD/minimap)
    if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
        int mx=GetMouseX(), my=GetMouseY();
        bool overUI = mouseIn(10,10,190,340) || mouseIn(SCREEN_W-180,SCREEN_H-180,170,170)
                    || mouseIn(10,SCREEN_H-100,SCREEN_W-20,90)
                    || (g_selAgentID>=0 && mouseIn(SCREEN_W-240,10,230,486));
        if(!overUI){
            float wx=(mx-SCREEN_W*0.5f)/g_cam.zoom + g_cam.cx;
            float wy=(my-SCREEN_H*0.5f)/g_cam.zoom + g_cam.cy;
            int tx=clampv((int)(wx/TILE_PX),0,g_worldSize-1);
            int ty=clampv((int)(wy/TILE_PX),0,g_worldSize-1);
            // try agents in that chunk first
            int best=-1; float bestD=2.0f;
            int cid=chunkOf(tx,ty);
            for(int idx:g_chunks[cid]){
                const Agent& a=g_agents[idx]; if(!a.alive) continue;
                float d=fabsf(a.posX-wx/TILE_PX)+fabsf(a.posY-wy/TILE_PX);
                if(d<bestD){ bestD=d; best=a.id; }
            }
            if(best>=0){ g_selAgentID=best; g_selTileX=-1; }
            else { g_selAgentID=-1; g_selTileX=tx; g_selTileY=ty; }
        }
    }
}

// ===== SECTION 7.1 — MENU SCREEN ============================================
static float g_menuRot=0;
static int menuScreen(){     // returns next screen (-1 = stay, -2 = exit)
    g_menuRot += 0.0008f; if(g_menuRot>1) g_menuRot-=1;
    ClearBackground(BG_SPACE);
    drawStars();
    drawPlanet(SCREEN_W/2, 230, 130, g_menuRot, g_menuRot*0.6f, false);

    const char* title="OMNI_VERSE";
    int tw=MeasureText(title,52);
    DrawText(title,(SCREEN_W-tw)/2,400,52,ACCENT);
    const char* sub="Living World Simulation";
    int sw=MeasureText(sub,14);
    DrawText(sub,(SCREEN_W-sw)/2,460,14,TEXT_DIM);

    int bw=200,bh=42,bx=(SCREEN_W-bw)/2,by=500;
    int next=-1;
    if(drawButton(bx,by,bw,bh,"PLAY",16)) next=SCR_GLOBE;
    if(drawButton(bx,by+52,bw,bh,"SETTINGS",16)) next=SCR_SETTINGS;
    if(drawButton(bx,by+104,bw,bh,"EXIT",16)) next=-2;

    DrawText("v5.0", SCREEN_W-44, SCREEN_H-20, 12, TEXT_DIM);
    // scan-line sweep (time-based so it animates before any sim has started)
    DrawRectangle(0, (int)(GetTime()*240) % SCREEN_H, SCREEN_W, 1, C(43,255,136,18));
    return next;
}

// ===== SECTION 7.2 — GLOBE SCREEN ===========================================
static float g_globeRot=0;
static int globeScreen(){
    g_globeRot += 0.0003f; if(g_globeRot>1) g_globeRot-=1;
    ClearBackground(BG_SPACE);
    drawStars();
    drawPlanet(330, SCREEN_H/2, 240, g_globeRot, g_globeRot*0.5f, true);

    int px=700, py=40, pw=540, ph=620;
    drawPanel(px,py,pw,ph,"PLANET ZENOBIA");
    int next=-1;
    int by=py+34;
    for(int i=0;i<8;i++){
        int bx=px+12, bw=pw-24, bh=42;
        bool hover=mouseIn(bx,by,bw,bh);
        bool sel=(i==g_selectedRegion);
        DrawRectangle(bx,by,bw,bh, sel?C(20,50,25,230):(hover?C(20,40,20,220):C(12,24,12,200)));
        DrawRectangleLines(bx,by,bw,bh, sel?ACCENT:C(43,255,136,50));
        DrawText(g_regions[i].name, bx+10, by+6, 16, sel?ACCENT:TEXT_BRIGHT);
        DrawRectangle(bx+10,by+28,8,8,CLIMATE_COLORS[g_regions[i].clim]);
        DrawText(CLIMATE_NAMES[g_regions[i].clim], bx+22, by+27, 9, TEXT_DIM);
        DrawText(TextFormat("lat %.0f  lon %.0f", g_regions[i].lat*180-90, g_regions[i].lon*360-180),
                 bx+bw-130, by+27, 9, TEXT_LABEL);
        if(hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) g_selectedRegion=i;
        by+=52;
    }

    // Launch button — active only when a region is selected
    bool canLaunch=(g_selectedRegion>=0);
    int lbx=px+12, lby=py+ph-96, lbw=pw-24, lbh=44;
    if(canLaunch){
        if(drawButton(lbx,lby,lbw,lbh,"LAUNCH SIMULATION",18)){
            g_activeRegion=g_selectedRegion; resetSimulation(true); next=SCR_GAME;
        }
        DrawRectangleLines(lbx-2,lby-2,lbw+4,lbh+4,ACCENT_GLOW);
    } else {
        DrawRectangle(lbx,lby,lbw,lbh,C(15,20,15,200));
        DrawRectangleLines(lbx,lby,lbw,lbh,C(60,70,60,120));
        const char* t="SELECT A REGION"; int t2=MeasureText(t,16);
        DrawText(t,lbx+(lbw-t2)/2,lby+(lbh-16)/2,16,C(120,130,120,180));
    }
    if(drawButton(px+12,py+ph-46,pw-24,34,"BACK",14)) next=SCR_MENU;
    return next;
}

// ===== SECTION 7.3 — SETTINGS SCREEN ========================================
static int g_popOptions[5]={250,500,1000,2000,5000};
static int g_worldOptions[4]={200,350,500,750};
static int g_popIdx=2, g_worldIdx=2;
static void drawSelector(int x,int y,int w,const char* label,const char* value,bool& dec,bool& inc){
    DrawText(label,x,y,9,TEXT_LABEL);
    int ay=y+12;
    dec = drawButton(x, ay, 26, 26, "<", 16);
    DrawRectangle(x+30, ay, w-66, 26, C(12,24,12,220));
    DrawRectangleLines(x+30, ay, w-66, 26, mouseIn(x+30,ay,w-66,26)?ACCENT:C(43,255,136,40));
    int vw=MeasureText(value,12);
    DrawText(value, x+30+((w-66)-vw)/2, ay+7, 12, TEXT_BRIGHT);
    inc = drawButton(x+w-26, ay, 26, 26, ">", 16);
}
static int settingsScreen(){
    ClearBackground(BG_SPACE);
    drawStars();
    int pw=860, ph=580, px=(SCREEN_W-pw)/2, py=(SCREEN_H-ph)/2;
    drawPanel(px,py,pw,ph,"SETTINGS");
    int next=-1;
    if(drawButton(px+pw-90,py+1,86,18,"CLOSE",12)) next=SCR_MENU;

    int colW=380;
    int x1=px+30, x2=px+pw/2+10, y=py+50;
    bool d,i;
    drawSelector(x1,y,colW,"POPULATION", TextFormat("%d",g_popOptions[g_popIdx]), d,i);
    if(d){ g_popIdx=(g_popIdx+4)%5; }
    if(i){ g_popIdx=(g_popIdx+1)%5; }
    drawSelector(x2,y,colW,"WORLD SIZE", TextFormat("%d",g_worldOptions[g_worldIdx]), d,i);
    if(d){ g_worldIdx=(g_worldIdx+3)%4; }
    if(i){ g_worldIdx=(g_worldIdx+1)%4; }
    y+=70;
    drawSelector(x1,y,colW,"START REGION", g_regions[g_activeRegion].name, d,i);
    if(d){ g_activeRegion=(g_activeRegion+7)%8; }
    if(i){ g_activeRegion=(g_activeRegion+1)%8; }
    drawSelector(x2,y,colW,"TIME SPEED", TextFormat("%dx",g_timeScale), d,i);
    if(d){ g_timeScale=g_timeScale<=1?8:g_timeScale/2; }
    if(i){ g_timeScale=g_timeScale>=8?1:g_timeScale*2; }
    y+=80;

    DrawText("EFFECTS", x1, y, 10, ACCENT); y+=18;
    auto checkbox=[&](int cx,int cy,const char* l,bool& v){
        DrawRectangle(cx,cy,18,18,C(12,24,12,220));
        DrawRectangleLines(cx,cy,18,18,C(43,255,136,60));
        if(v){ DrawRectangle(cx+4,cy+4,10,10,ACCENT); }
        DrawText(l,cx+26,cy+4,11,TEXT_BRIGHT);
        if(mouseIn(cx,cy,160,18) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) v=!v;
    };
    checkbox(x1,y,"Rain & weather",g_cfgRain);
    checkbox(x1+200,y,"Night overlay",g_cfgNight);
    checkbox(x1+400,y,"Cloud layer",g_cfgClouds);
    y+=44;

    DrawText("PRESETS", x1, y, 10, ACCENT); y+=18;
    if(drawButton(x1,y,160,32,"PERFORMANCE",12)){ g_popIdx=1; g_worldIdx=0; g_cfgRain=false; g_cfgClouds=false; }
    if(drawButton(x1+176,y,160,32,"BALANCED",12)){ g_popIdx=2; g_worldIdx=2; g_cfgRain=true; g_cfgClouds=true; g_cfgNight=true; }
    if(drawButton(x1+352,y,160,32,"EXTREME",12)){ g_popIdx=4; g_worldIdx=3; g_cfgRain=true; g_cfgClouds=true; }
    y+=60;

    if(drawButton(px+pw/2-100, py+ph-50, 200, 36, "APPLY", 16)){
        g_cfgPopulation=g_popOptions[g_popIdx];
        g_cfgWorldSize=g_worldOptions[g_worldIdx];
        addLog("Settings applied", ACCENT);
        next=SCR_MENU;
    }
    return next;
}

// ===== SECTION — MAIN =======================================================
int main(){
    InitWindow(SCREEN_W, SCREEN_H, "OMNI_VERSE v5.0");
    SetTargetFPS(60);
    SetExitKey(0);

    initStars();
    generatePlanet();

    ScreenID screen = SCR_MENU;

    while(!WindowShouldClose()){
        // ---- update ----
        if(screen==SCR_GAME && g_simRunning){
            // 2.5 simulation throttle (cap ticks-per-frame by population)
            g_simAccum += (float)g_timeScale;
            int cap = g_alive<2000 ? 6 : (g_alive<5000 ? 4 : 2);
            int steps=0;
            while(g_simAccum>=1.0f && steps<cap){ stepSim(); g_simAccum-=1.0f; steps++; }
            if(g_simAccum>cap+1) g_simAccum=(float)(cap+1);
        }
        if(screen==SCR_GAME) gameInput();
        if(IsKeyPressed(KEY_ESCAPE)){
            if(screen==SCR_GAME){
                if(g_selAgentID>=0||g_selTileX>=0){ g_selAgentID=-1; g_selTileX=-1; }
                else screen=SCR_MENU;
            } else if(screen!=SCR_MENU) screen=SCR_MENU;
        }

        // ---- draw ----
        BeginDrawing();
        int next=-1;
        switch(screen){
            case SCR_MENU:     next=menuScreen(); break;
            case SCR_GLOBE:    next=globeScreen(); break;
            case SCR_SETTINGS: next=settingsScreen(); break;
            case SCR_GAME:     renderGame(); break;
        }
        EndDrawing();

        if(next==-2) break;
        if(next>=0) screen=(ScreenID)next;
    }

    CloseWindow();
    return 0;
}
