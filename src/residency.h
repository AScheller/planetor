#pragma once
#include <unordered_map>
#include <bit>
// A cube tile's fixed center and angular width identify it across camera moves.
// Only the camera-relative offset changes each frame. Keep that out of the key.
struct TerrainCache {
    using Key=std::array<uint32_t,4>;
    struct Hash {
        size_t operator()(const Key& k)const {
            return mix32(k[0]^mix32(k[1])^mix32(k[2])^mix32(k[3]));
        }
    };
    struct Slot {Key key{};uint64_t used=0;};
    std::unordered_map<Key,UINT,Hash> lookup;
    std::vector<Slot> slots=std::vector<Slot>(maxPatches);
    std::array<float,14> shape{};
    Atlas atlas;
    uint32_t seed=0;
    uint64_t frame=0;
    UINT cursor=0;
    UINT bind(){
        std::array<float,14> next{world.sea,world.relief,world.scale,world.warp,world.ridges,world.erosion,world.rugged,
             world.sourceArea,world.runoffScale,world.riverWidth,world.meander,world.bankWidth,world.lakeSize,world.lakeMin};
        if(shape!=next || seed!=world.seed||atlas!=world.network){
            atlas=world.network;
            lookup.clear();cursor=0;shape=next;seed=world.seed;
            std::fill(slots.begin(),slots.end(),Slot{});
        }
        ++frame;
        UINT missing=0;
        for(auto& patch:patches){
            auto hit=lookup.find(std::bit_cast<Key>(patch.center));
            patch.dv.w=hit==lookup.end()?1.f:0.f;
            if(hit==lookup.end())continue;
            slots[hit->second].used=frame;
            patch.du.w=float(hit->second);
        }
        for(auto& patch:patches)if(patch.dv.w){
            while(slots[cursor].used==frame)cursor=(cursor+1)%maxPatches;
            Slot& slot=slots[cursor];
            if(slot.used)lookup.erase(slot.key);
            slot={std::bit_cast<Key>(patch.center),frame};
            lookup.emplace(slot.key,cursor);
            patch.du.w=float(cursor);
            cursor=(cursor+1)%maxPatches;
            ++missing;
        }
        return missing;
    }
};
