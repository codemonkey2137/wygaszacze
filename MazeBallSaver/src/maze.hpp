#pragma once
#include "math.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace mb {

enum WallBits : uint8_t { WN=1, WE=2, WS=4, WW=8 };
enum class TileFeature : uint8_t { Plain, Bump, Dip, Step, Rail, Ramp, Bridge, Hole, Trapdoor, Trampoline, Magnet, MovingPlatform, Pendulum };

struct MazeCell {
    uint8_t walls{WN|WE|WS|WW};
    uint8_t level{0};
    TileFeature feature{TileFeature::Plain};
    float baseHeight{0.f};
    float phase{0.f};
    int pathIndex{-1};
};

struct MazeConfig {
    int width{25};
    int height{17};
    float cellSize{1.0f};
    float loopRemoval{0.12f};
    uint64_t seed{0xC0FFEE123456789ull};
};

struct WallSegment {
    Aabb box{};
    int id{};
    int revealOrder{};
};

struct Maze {
    MazeConfig cfg{};
    std::vector<MazeCell> cells;
    std::vector<int> solution;
    std::vector<WallSegment> walls;
    int start{0};
    int goal{0};
    int showcaseTrap{-1};
    int generationEdges{0};

    int index(int x,int y) const { return y*cfg.width+x; }
    bool inside(int x,int y) const { return x>=0&&y>=0&&x<cfg.width&&y<cfg.height; }
    MazeCell& at(int x,int y){return cells[index(x,y)];}
    const MazeCell& at(int x,int y) const{return cells[index(x,y)];}
    Vec2 cellCenter(int idx) const;
    float halfWidth() const { return 0.5f*cfg.width*cfg.cellSize; }
    float halfHeight() const { return 0.5f*cfg.height*cfg.cellSize; }
};

class MazeGenerator {
public:
    static Maze generate(const MazeConfig& cfg);
    static bool solveAStar(Maze& maze);
private:
    static void carveBacktracker(Maze& maze,Rng& rng);
    static void addLoops(Maze& maze,Rng& rng);
    static void assignTerrain(Maze& maze,Rng& rng);
    static void buildWalls(Maze& maze,Rng& rng);
};

float terrainHeight(const Maze& maze,float x,float y,float t,bool trapdoorOpen=true);
Vec3 terrainNormal(const Maze& maze,float x,float y,float t,bool trapdoorOpen=true);
TileFeature terrainFeatureAt(const Maze& maze,float x,float y,int* outCell=nullptr);
bool isHoleAt(const Maze& maze,float x,float y,float t);

}
