#include "router.hh"
#include "address.hh"

#include <cstdint>
#include <iostream>
#include <limits>
#include <utility>

using namespace std;

// route_prefix: The "up-to-32-bit" IPv4 address prefix to match the datagram's destination address against
// prefix_length: For this route to be applicable, how many high-order (most-significant) bits of
//    the route_prefix will need to match the corresponding bits of the datagram's destination address?
// next_hop: The IP address of the next hop. Will be empty if the network is directly attached to the router (in
//    which case, the next hop address should be the datagram's final destination).
// interface_num: The index of the interface to send the datagram out on.
void Router::add_route( const uint32_t route_prefix,
                        const uint8_t prefix_length,
                        const optional<Address> next_hop,
                        const size_t interface_num )
{
  cerr << "DEBUG: adding route " << Address::from_ipv4_numeric( route_prefix ).ip() << "/"
       << static_cast<int>( prefix_length ) << " => " << ( next_hop.has_value() ? next_hop->ip() : "(direct)" )
       << " on interface " << interface_num << "\n";

  int32_t protype = 0x80000000;
  // int32_t all_1 = 0xffffffff;
  uint8_t is_0 = !( !prefix_length );
  int32_t sq = ( protype ^ ( static_cast<uint32_t>( !is_0 ) << 31 ) );
  int32_t tmp = ( ( prefix_length ^ ( static_cast<uint8_t>( !is_0 ) ) ) - 1 );
  uint32_t save = static_cast<uint32_t>( sq >> tmp ) & route_prefix;
  reouteTable[{ save, prefix_length }] = { next_hop, interface_num };
}

// Go through all the interfaces, and route every incoming datagram to its proper outgoing interface.
void Router::route()
{
  for ( auto pt : _interfaces ) {
    auto& dataQueue = pt->datagrams_received();
    while ( !dataQueue.empty() ) {
      if ( dataQueue.front().header.ttl == 0 || dataQueue.front().header.ttl == 1 ) {
        dataQueue.pop();
        continue;
      }
      int max = -1;
      pair<uint32_t, uint8_t> mostLong {};
      for ( auto it : reouteTable ) {
        int32_t protype = 0x80000000;
        uint8_t is_0 = !( !it.first.second );
        int32_t sq = ( protype ^ ( static_cast<uint32_t>( !is_0 ) << 31 ) );
        int32_t tmp = ( ( it.first.second ^ ( static_cast<uint8_t>( !is_0 ) ) ) - 1 );
        uint32_t save = static_cast<uint32_t>( sq >> tmp ) & dataQueue.front().header.dst;
        bool is_match = !( it.first.first ^ ( save ) );
        if ( is_match ) {
          if ( max < it.first.second ) {
            max = it.first.second;
            mostLong = it.first;
          }
        }
      }
      if ( max > -1 ) {
        auto [jump, inter_unm] = reouteTable.find( mostLong )->second;
        auto sen = dataQueue.front();
        sen.header.ttl -= 1;
        sen.header.compute_checksum();
        if ( jump == nullopt ) {

          this->interface( inter_unm )
            ->send_datagram( sen, Address::from_ipv4_numeric( dataQueue.front().header.dst ) );
        } else {
          this->interface( inter_unm )->send_datagram( sen, *jump );
        }
      }
      dataQueue.pop();
    }
  }
}
