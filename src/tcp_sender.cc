#include "tcp_sender.hh"
#include "tcp_config.hh"
#include "tcp_sender_message.hh"
#include "wrapping_integers.hh"
#include <cmath>
#include <cstdint>
#include <deque>
#include <type_traits>

using namespace std;

uint64_t TCPSender::sequence_numbers_in_flight() const
{ return senquenceNumbers; }

uint64_t TCPSender::consecutive_retransmissions() const
{ return retransmissionTime; }

void TCPSender::push( const TransmitFunction& transmit )
{
  auto window_sizee = window_size;
  if ( window_size == 0 ) {
    window_sizee = 1;
  }
  if ( ( !input_.reader().is_finished() && input_.reader().bytes_buffered() == 0 && isSyn )
       || window_sizee <= senquenceNumbers || isFin )
    return;
  string con;
  read( input_.reader(),
        min( { reader().bytes_buffered(), static_cast<uint64_t>( window_sizee - senquenceNumbers - !isSyn ) } ),
        con );
  for ( size_t i = 0;
        i < con.size() || !isSyn || ( window_sizee > senquenceNumbers && reader().is_finished() && !isFin );
        i += TCPConfig::MAX_PAYLOAD_SIZE ) {
    // TCPSenderMessage makePake {
    //   Wrap32::wrap( sentNumbers, isn_ ),
    //   !isSyn,
    //   con.substr( i, min( TCPConfig::MAX_PAYLOAD_SIZE, con.size() - i ) ),
    //   min( TCPConfig::MAX_PAYLOAD_SIZE, con.size() - i ) < window_sizee - senquenceNumbers - !isSyn
    //     ? i + TCPConfig::MAX_PAYLOAD_SIZE >= con.size() + !isSyn ? reader().is_finished() : false
    //     : false,
    //   reader().has_error() };
    TCPSenderMessage makePake { Wrap32::wrap( sentNumbers, isn_ ),
                                !isSyn,
                                con.substr( i, min( TCPConfig::MAX_PAYLOAD_SIZE, con.size() - i ) ),
                                min( TCPConfig::MAX_PAYLOAD_SIZE, con.size() - i )
                                    < window_sizee - senquenceNumbers - !isSyn
                                  && i + TCPConfig::MAX_PAYLOAD_SIZE >= con.size() && reader().is_finished(),
                                reader().has_error() };

    transmit( makePake );
    isFin = makePake.FIN;
    isSyn = true;
    sentNumbers += makePake.sequence_length();
    senquenceNumbers += makePake.sequence_length();
    unconfirmedList.push( move( makePake ) );
    if ( !isTimerStarted ) {
      isTimerStarted = true;
      passedTime = 0;
    }
  }
}

TCPSenderMessage TCPSender::make_empty_message() const
{ return { isn_.wrap( sentNumbers, isn_ ), false, {}, false, reader().has_error() }; }

void TCPSender::receive( const TCPReceiverMessage& msg )
{
  if ( msg.RST )
    return input_.reader().set_error();
  window_size = msg.window_size;
  if ( msg.ackno->unwrap( isn_, sentNumbers ) >= ack && msg.ackno->unwrap( isn_, sentNumbers ) <= sentNumbers ) {
    while ( !unconfirmedList.empty() ) {
      if ( msg.ackno->unwrap( isn_, sentNumbers )
           >= unconfirmedList.front().sequence_length()
                + unconfirmedList.front().seqno.unwrap( isn_, sentNumbers ) ) {
        ack = unconfirmedList.front().sequence_length() + unconfirmedList.front().seqno.unwrap( isn_, sentNumbers );
        senquenceNumbers -= unconfirmedList.front().sequence_length();
        current_RTO_ms_ = initial_RTO_ms_;
        unconfirmedList.pop();
        retransmissionTime = 0;
        passedTime = 0;
        isTimerStarted = false;
      } else {
        break;
      }
    }
  }
  if ( !unconfirmedList.empty() && !isTimerStarted ) {
    isTimerStarted = true;
    passedTime = 0;
  }
}

void TCPSender::tick( uint64_t ms_since_last_tick, const TransmitFunction& transmit )
{
  if ( isTimerStarted && passedTime + ms_since_last_tick >= this->current_RTO_ms_ ) {
    ++retransmissionTime;
    transmit( unconfirmedList.front() );
    if ( window_size != 0 ) {
      current_RTO_ms_ = current_RTO_ms_ * 2;
    }
    passedTime = 0;
  } else {
    passedTime += ms_since_last_tick;
  }
}
