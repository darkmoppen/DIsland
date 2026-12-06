#include "../src/media_art.hpp"
#include <cassert>
#include <iostream>

using namespace std::chrono_literals;
using namespace winrt::Windows::Storage::Streams;
static RandomAccessStreamReference thumbnail(uint8_t shade){
    // One opaque 1x1 24-bit BMP pixel, including row padding.
    std::vector<uint8_t> bytes(58);
    bytes[0]='B'; bytes[1]='M'; bytes[2]=58; bytes[10]=54; bytes[14]=40;
    bytes[18]=bytes[22]=bytes[26]=1; bytes[28]=24; bytes[54]=shade;
    InMemoryRandomAccessStream stream;
    DataWriter writer(stream);
    writer.WriteBytes(bytes);
    writer.StoreAsync().get();
    writer.DetachStream();
    stream.Seek(0);
    return RandomAccessStreamReference::CreateFromStream(stream);
}
int wmain(){
    winrt::init_apartment();
    auto root=std::filesystem::current_path();
    MediaArt art(root);
    auto now=MediaArt::Clock::now();
    auto first=thumbnail(1), next=thumbnail(2), replacement=thumbnail(3);
    auto settle=[&](auto ref){
        for(int i=0;i<100;++i){
            art.poll(ref,now);
            if(!art.busy())return;
            std::this_thread::sleep_for(5ms);
        }
        assert(false);
    };
    auto check=[&](int color){
        std::ifstream f(std::filesystem::path(art.path()),std::ios::binary);
        f.seekg(54);assert(f.get()==color);
    };
    art.reset();settle(first);check(1);
    auto old=art.path();
    now+=20s;art.poll(first,now); // Old result may already be ready, but not consumed.
    art.reset();assert(art.path().empty()&&!art.busy());
    settle(RandomAccessStreamReference{nullptr});assert(art.path().empty());
    now+=2s;settle(next);check(2);assert(art.path()!=old);
    old=art.path();now+=20s;settle(next);assert(art.path()==old);
    now+=20s;settle(replacement);check(3);assert(art.path()!=old);
    // Same metadata, different session: media.cpp's session transition calls reset.
    art.reset();settle(first);check(1);
    std::cout<<"changing-track artwork fixture passed\n";
}
