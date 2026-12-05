// Independent harness for sarihammad/market-data-parser: parse throughput over a
// contiguous, length-prefixed ITCH 5.0 stream (60% Add Order, 40% Execute).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include "itch_parser.hpp"
using namespace fast_market;
using clk = std::chrono::steady_clock;
static uint16_t b16(uint16_t x){return __builtin_bswap16(x);} static uint32_t b32(uint32_t x){return __builtin_bswap32(x);} static uint64_t b64(uint64_t x){return __builtin_bswap64(x);}
int main(){
  const size_t N = 20'000'000;
  std::vector<uint8_t> buf; buf.reserve(N * 40);
  std::mt19937 rng(7); std::uniform_int_distribution<int> d(0,9);
  for (size_t i=0;i<N;++i){
    if (d(rng) < 6){ AddOrderMessage m{}; m.header.message_type=(uint8_t)MessageType::ADD_ORDER; m.header.stock_locate=b16(1); m.header.tracking_number=b16((uint16_t)i); m.header.timestamp=b64(i*1000);
      m.order_reference_number=b64(i); m.buy_sell_indicator='B'; m.shares=b32(100); std::memcpy(m.stock.data(),"AAPL    ",8); m.price=b32(1500000+(uint32_t)(i%100));
      uint16_t len=b16(sizeof m); buf.insert(buf.end(),(uint8_t*)&len,(uint8_t*)&len+2); buf.insert(buf.end(),(uint8_t*)&m,(uint8_t*)&m+sizeof m);
    } else { ExecuteOrderMessage m{}; m.header.message_type=(uint8_t)MessageType::EXECUTE_ORDER; m.header.stock_locate=b16(1); m.header.tracking_number=b16((uint16_t)i); m.header.timestamp=b64(i*1000);
      m.order_reference_number=b64(i); m.executed_shares=b32(50); m.match_number=b64(i);
      uint16_t len=b16(sizeof m); buf.insert(buf.end(),(uint8_t*)&len,(uint8_t*)&len+2); buf.insert(buf.end(),(uint8_t*)&m,(uint8_t*)&m+sizeof m); }
  }
  ITCHParser p; std::vector<double> ns; uint64_t chk=0, ok=0;
  for (int r=0;r<7;++r){
    auto t0=clk::now(); const uint8_t* q=buf.data(); const uint8_t* e=q+buf.size();
    while(q<e){ uint16_t len=b16(*(const uint16_t*)q); q+=2; auto m=p.parse(q,len); if(m){ ++ok; chk += (m->type==MessageType::ADD_ORDER)? m->add_order.price + m->add_order.order_reference_number : m->execute_order.executed_shares; } q+=len; }
    ns.push_back(std::chrono::duration<double,std::nano>(clk::now()-t0).count());
  }
  std::sort(ns.begin(),ns.end()); double med=ns[3];
  std::printf("sizeof Add=%zu Exec=%zu  parsed=%llu/%zu  chk=%llu\n", sizeof(AddOrderMessage), sizeof(ExecuteOrderMessage), (unsigned long long)ok/7, N, (unsigned long long)chk%1000);
  std::printf("ITCH parse: %.2f ns/msg  %.0f M msgs/s  %.2f GB/s (median of 7, %zu msgs)\n", med/N, N/med*1e3, buf.size()/med, N);
}
