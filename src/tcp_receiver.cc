#include "tcp_receiver.hh"
#include "tcp_receiver_message.hh"
#include "wrapping_integers.hh"
#include <cstdint>
#include <optional>

using namespace std;

void TCPReceiver::receive( TCPSenderMessage message )
{
  if ( message.RST )
    return reassembler_.reader().set_error();
  if ( !bool( pointer ) && message.SYN )
    pointer = message.seqno;
  if ( !bool( pointer ) )
    return;
  this->reassembler_.insert( message.seqno.unwrap( *pointer, reassembler_.writer().bytes_pushed() ) + message.SYN
                               - 1,
                             std::move( message.payload ),
                             message.FIN );
}

TCPReceiverMessage TCPReceiver::send() const

{
  auto minx = min( reassembler_.writer().available_capacity(), static_cast<uint64_t>( UINT16_MAX ) );
  return TCPReceiverMessage {
    bool( this->pointer )
      ? optional<Wrap32> { Wrap32::wrap(
          1 + reassembler_.writer().bytes_pushed() + reassembler_.writer().is_closed(), *pointer ) }
      : nullopt,
    static_cast<uint16_t>( minx ),
    reassembler_.writer().has_error() };
}
