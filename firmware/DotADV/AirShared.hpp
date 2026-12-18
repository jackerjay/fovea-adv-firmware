#pragma once
#include "AirConfig.hpp"
#include <atomic>
namespace dot::air {
// Only the worker touches the filesystem, TLS state or network. Main loop
// owns interaction and can revoke the worker's permission between blocks.
struct Shared {
  std::atomic<bool> active{false},cancel{false},approve{false},power{false};
  std::atomic<uint32_t> done{0},total{0},since{0},build{0},version{0};
  std::atomic<Stage> stage{Stage::Idle};
  std::atomic<Result> result{Result::Disabled};
  Settings settings{};
  uint32_t failedBuild=0;
  bool running()const{return active.load();}
  void progress(Stage step,uint32_t n,uint32_t size){
    total=size;done=n;
    if(step!=stage.load()){since=millis();stage=step;}
  }
};
inline Shared shared;
} // namespace dot::air
