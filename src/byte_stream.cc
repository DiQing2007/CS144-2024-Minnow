#include "byte_stream.hh"
#include <iterator>
#include <sched.h>

using namespace std;

ByteStream::ByteStream( uint64_t capacity ) : capacity_( capacity ), buffer( capacity ), availableSize( capacity )
{}

bool Writer::is_closed() const
{ return this->closed; }

void Writer::push( string data )
{
  if ( data.size() == 0 ) {
    return;
  }
  auto remainSzie = available_capacity();
  [[unlikely]] if ( remainSzie == 0 ) {
    return;
  }
  bool left = remainSzie <= data.size();
  if ( left ) {
    if ( writerIndex % capacity_ + remainSzie < capacity_ ) {
      std::copy( data.begin(), data.begin() + remainSzie, buffer.begin() + ( writerIndex % capacity_ ) );
    } else {
      std::copy( data.begin(),
                 data.begin() + ( capacity_ - writerIndex % capacity_ ),
                 buffer.begin() + ( writerIndex % capacity_ ) );
      std::copy(
        data.begin() + ( capacity_ - writerIndex % capacity_ ), data.begin() + remainSzie, buffer.begin() );
    }
    writerIndex += remainSzie;
    availableSize -= remainSzie;
    full = true;
  } else {
    if ( writerIndex % capacity_ + data.size() < capacity_ ) {
      std::copy( data.begin(), data.begin() + data.size(), buffer.begin() + ( writerIndex % capacity_ ) );
    } else {
      std::copy( data.begin(),
                 data.begin() + ( capacity_ - writerIndex % capacity_ ),
                 buffer.begin() + ( writerIndex % capacity_ ) );
      std::copy(
        data.begin() + ( capacity_ - writerIndex % capacity_ ), data.begin() + data.size(), buffer.begin() );
    }
    writerIndex += data.size();
    availableSize -= data.size();
  }
  empety = false;
  return;
}

void Writer::close()
{ this->closed = true; }

uint64_t Writer::available_capacity() const
{
  if ( full )
    return 0;
  else
    return availableSize;
}

uint64_t Writer::bytes_pushed() const
{ return writerIndex; }

bool Reader::is_finished() const
{ return empety && closed; }

uint64_t Reader::bytes_popped() const
{ return readerIndex; }

string_view Reader::peek() const
{
  if ( empety ) {
    return {};
  }
  if ( readerIndex % capacity_ < writerIndex % capacity_ ) {
    return { buffer.begin() + readerIndex % capacity_, buffer.begin() + writerIndex % capacity_ };
  } else {
    return { buffer.begin() + readerIndex % capacity_, buffer.end() };
  }
}

void Reader::pop( uint64_t len )
{
  if ( len == 0 ) {
    return;
  }
  if ( len >= bytes_buffered() ) {
    availableSize += bytes_buffered();
    readerIndex += bytes_buffered();
    empety = true;
  } else {
    readerIndex += len;
    availableSize += len;
  }
  full = false;
  return;
}

uint64_t Reader::bytes_buffered() const
{ return writerIndex - readerIndex; }
