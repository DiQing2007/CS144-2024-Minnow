#include <cstddef>
#include <execution>
#include <filesystem>
#include <iostream>
#include <utility>

#include "address.hh"
#include "arp_message.hh"
#include "ethernet_frame.hh"
#include "ethernet_header.hh"
#include "exception.hh"
#include "ipv4_datagram.hh"
#include "network_interface.hh"
#include "parser.hh"

using namespace std;

//! \param[in] ethernet_address Ethernet (what ARP calls "hardware") address of the interface
//! \param[in] ip_address IP (what ARP calls "protocol") address of the interface
NetworkInterface::NetworkInterface( string_view name,
                                    shared_ptr<OutputPort> port,
                                    const EthernetAddress& ethernet_address,
                                    const Address& ip_address )
  : name_( name )
  , port_( notnull( "OutputPort", move( port ) ) )
  , ethernet_address_( ethernet_address )
  , ip_address_( ip_address )
{
  cerr << "DEBUG: Network interface has Ethernet address " << to_string( ethernet_address ) << " and IP address "
       << ip_address.ip() << "\n";
}

//! \param[in] dgram the IPv4 datagram to be sent
//! \param[in] next_hop the IP address of the interface to send it to (typically a router or default gateway, but
//! may also be another host if directly connected to the same network as the destination) Note: the Address type
//! can be converted to a uint32_t (raw 32-bit IP address) by using the Address::ipv4_numeric() method.
void NetworkInterface::send_datagram( const InternetDatagram& dgram, const Address& next_hop )
{
  if ( rapCache.contains( next_hop.ipv4_numeric() ) ) {
    EthernetFrame reply { EthernetHeader { rapCache.find( next_hop.ipv4_numeric() )->second.first,
                                           ethernet_address_,
                                           EthernetHeader::TYPE_IPv4 },
                          serialize( dgram ) };
    transmit( reply );
  } else {
    unsendDgram[next_hop.ipv4_numeric()].push_back( dgram );
    if ( !sentArpPasstime.contains( next_hop.ipv4_numeric() )
         || ( sentArpPasstime[next_hop.ipv4_numeric()] >= 5000 ) ) {
      ARPMessage arpmessage {};
      arpmessage.sender_ip_address = ip_address_.ipv4_numeric();
      arpmessage.sender_ethernet_address = ethernet_address_;
      arpmessage.target_ip_address = next_hop.ipv4_numeric();
      arpmessage.opcode = ARPMessage::OPCODE_REQUEST;
      EthernetFrame repley { EthernetHeader { ETHERNET_BROADCAST, ethernet_address_, EthernetHeader::TYPE_ARP },
                             serialize( move( arpmessage ) ) };
      transmit( repley );
      sentArpPasstime[next_hop.ipv4_numeric()] = 0;
    }
  }
}

//! \param[in] frame the incoming Ethernet frame
void NetworkInterface::recv_frame( const EthernetFrame& frame )
{
  if ( frame.header.dst != this->ethernet_address_ && frame.header.dst != ETHERNET_BROADCAST ) {
    return;
  } else {
    if ( frame.header.type == EthernetHeader::TYPE_IPv4 ) {
      auto p = InternetDatagram {};
      if ( parse( p, frame.payload ) ) {
        datagrams_received_.push( move( p ) );
      }
    } else if ( frame.header.type == EthernetHeader::TYPE_ARP ) {
      auto p = ARPMessage {};
      if ( parse( p, frame.payload ) ) {
        rapCache[p.sender_ip_address] = make_pair( p.sender_ethernet_address, 0 );
        if ( sentArpPasstime.contains( p.sender_ip_address ) ) {
          sentArpPasstime.erase( p.sender_ip_address );
        }
        if ( unsendDgram.contains( p.sender_ip_address ) ) {
          for ( auto& data : unsendDgram[p.sender_ip_address] ) {
            EthernetFrame reply {
              EthernetHeader { p.sender_ethernet_address, ethernet_address_, EthernetHeader::TYPE_IPv4 },
              serialize( data ) };
            transmit( reply );
          }
          unsendDgram.erase( p.sender_ip_address );
        }
        if ( p.opcode == ARPMessage::OPCODE_REQUEST && p.target_ip_address == this->ip_address_.ipv4_numeric() ) {
          auto reply = ARPMessage {};
          reply.sender_ip_address = ip_address_.ipv4_numeric();
          reply.sender_ethernet_address = ethernet_address_;
          reply.target_ip_address = p.sender_ip_address;
          reply.target_ethernet_address = p.sender_ethernet_address;
          reply.opcode = ARPMessage::OPCODE_REPLY;
          EthernetFrame rep {
            EthernetHeader { p.sender_ethernet_address, ethernet_address_, EthernetHeader::TYPE_ARP },
            serialize( reply ) };
          transmit( move( rep ) );
        }
      }
    }
  }
}

//! \param[in] ms_since_last_tick the number of milliseconds since the last call to this method
void NetworkInterface::tick( const size_t ms_since_last_tick )
{
  for ( auto it = rapCache.begin(); it != rapCache.end(); ) {
    auto& [address, datagramArray] = *it;
    if ( datagramArray.second + ms_since_last_tick >= 30000 ) {
      it = rapCache.erase( it );
    } else {
      datagramArray.second += ms_since_last_tick;
      ++it;
    }
  }
  for ( auto& tmp : sentArpPasstime ) {
    tmp.second += ms_since_last_tick;
  }
}
