#include "wrapping_integers.hh"
#include <algorithm>
#include <cstdint>
#include <random>

using namespace std;

Wrap32 Wrap32::wrap( uint64_t n, Wrap32 zero_point )
{ return Wrap32( static_cast<uint32_t>( ( static_cast<uint64_t>( zero_point.raw_value_ ) + n ) & 0xffffffff ) ); };

uint64_t Wrap32::unwrap( Wrap32 zero_point, uint64_t checkpoint ) const
{
  auto raw = static_cast<uint64_t>( this->raw_value_ );
  auto zero = static_cast<uint64_t>( zero_point.raw_value_ );
  uint64_t r1 = ( ( raw - zero ) & 0xffffffff ) | ( checkpoint & 0xffffffff00000000 );
  uint64_t r2 = r1 + 0x100000000;
  uint64_t r3 = r1 - 0x100000000;
  uint64_t p1 = max( r1, checkpoint ) - min( r1, checkpoint );
  uint64_t p2 = max( r2, checkpoint ) - min( r2, checkpoint );
  uint64_t p3 = max( r3, checkpoint ) - min( r3, checkpoint );
  if ( min( { p1, p2, p3 } ) == p1 )
    return r1;
  else if ( min( { p1, p2, p3 } ) == p2 )
    return r2;
  else
    return r3;
}
