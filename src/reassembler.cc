#include "reassembler.hh"
#include <cstdint>
#include <random>
#include <string_view>
#include <sys/types.h>

using namespace std;

void Reassembler::insert( uint64_t first_index, string data, bool is_last_substring )
{
  if ( is_last_substring ) [[unlikely]] {
    tail = first_index + data.size();
  }
  if ( first_index > nextBite ) {
    if ( first_index - nextBite >= output_.writer().available_capacity() ) {
      return;
    }
    string tess
      = { data.begin(),
          data.begin() + min( output_.writer().available_capacity() - ( first_index - nextBite ), data.size() ) };

    auto [a, b] = tmpStored.insert( { first_index, { tess }, is_last_substring } );
    if ( !b && get<1>( *a ).size() < data.size() ) {
      tmpStored.erase( *a );
      tmpStored.insert( { first_index, tess, is_last_substring } );
    }

    return;
  }
  {
    auto before = output_.writer().available_capacity();
    string tes = data.substr( min( nextBite - first_index, data.size() ) );
    this->output_.writer().push( tes );
    auto after = output_.writer().available_capacity();
    nextBite += static_cast<uint64_t>( before - after );

    if ( is_last_substring && nextBite == tail ) [[unlikely]] {
      output_.writer().close();
      return;
    }
    for ( auto tmp = tmpStored.begin(); tmp != tmpStored.end(); ) {
      if ( get<0>( *tmp ) > nextBite ) {
        break;
      }
      auto before1 = output_.writer().available_capacity();
      string putt = get<1>( *tmp );
      this->output_.writer().push( putt.substr( min( nextBite - get<0>( *tmp ), putt.size() ) ) );
      auto after1 = output_.writer().available_capacity();
      nextBite += static_cast<uint64_t>( before1 - after1 );

      if ( get<2>( *tmp ) && nextBite == tail ) [[unlikely]] {
        tmpStored.erase( tmp );
        output_.writer().close();
        return;
      }
      tmp = tmpStored.erase( tmp );
    }
  }
  return;
}

uint64_t Reassembler::bytes_pending() const
{
  uint64_t sum = 0;
  uint64_t pervTail = 0;
  for ( auto p : tmpStored ) {
    if ( get<0>( p ) < pervTail ) {
      sum += max( pervTail, get<0>( p ) + get<1>( p ).size() ) - pervTail;
      pervTail = max( pervTail, get<0>( p ) + get<1>( p ).size() );
    } else {
      sum += get<1>( p ).size();
      pervTail = get<0>( p ) + get<1>( p ).size();
    }
  }
  return sum;
}
