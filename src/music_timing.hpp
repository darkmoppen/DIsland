#pragma once
#include <algorithm>
#include <cmath>
namespace di {
// Metadata and thumbnails are not published atomically by all SMTC clients.
struct ArtworkSchedule {
 double next=0; int misses=0;
 void reset(){next=0;misses=0;}
 bool due(double now)const{return now>=next;}
 void finish(double now,bool available){misses=available?0:std::min(5,misses+1);next=now+(available?30.:std::min(8.,.5*(1<<misses)));}
};
}
