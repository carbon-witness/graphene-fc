#include <fc/network/any_ip.hpp>
#include <fc/variant.hpp>
#include <fc/exception/exception.hpp>
#include <fc/crypto/city.hpp>

#include <boost/asio/ip/address.hpp>

#include <cstring>

namespace fc { namespace ip {

  namespace {
    bool in_v4_range( uint32_t v4, uint32_t net, unsigned prefix_length )
    {
      const uint32_t mask = prefix_length == 0 ? 0 : ~uint32_t(0) << (32 - prefix_length);
      return (v4 & mask) == (net & mask);
    }

    constexpr uint32_t v4( uint8_t a, uint8_t b, uint8_t c, uint8_t d )
    {
      return (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(c) << 8) | uint32_t(d);
    }

    any_address from_asio( const boost::asio::ip::address& a )
    {
      if( a.is_v4() )
        return any_address::from_v4_uint( a.to_v4().to_uint() );
      const auto bytes = a.to_v6().to_bytes();
      any_address::v6_bytes_type out;
      std::memcpy( out.data(), bytes.data(), out.size() );
      return any_address::from_v6_bytes( out );
    }
  }

  any_address::any_address()
  : _v6(false)
  {
    _bytes.fill(0);
  }

  any_address::any_address( const address& v4 )
  : any_address( from_v4_uint( uint32_t(v4) ) )
  {}

  any_address::any_address( const std::string& s )
  : any_address()
  {
    try
    {
      *this = from_asio( boost::asio::ip::make_address( s ) );
    }
    FC_RETHROW_EXCEPTIONS( warn, "error parsing IP address ${address}", ("address", s) )
  }

  any_address any_address::from_v4_uint( uint32_t v4 )
  {
    any_address a;
    a._bytes[0] = uint8_t(v4 >> 24);
    a._bytes[1] = uint8_t(v4 >> 16);
    a._bytes[2] = uint8_t(v4 >> 8);
    a._bytes[3] = uint8_t(v4);
    return a;
  }

  any_address any_address::from_v6_bytes( const v6_bytes_type& bytes )
  {
    static const uint8_t v4_mapped_prefix[12] = { 0,0,0,0, 0,0,0,0, 0,0,0xff,0xff };
    if( std::memcmp( bytes.data(), v4_mapped_prefix, sizeof(v4_mapped_prefix) ) == 0 )
      return from_v4_uint( v4( bytes[12], bytes[13], bytes[14], bytes[15] ) );
    any_address a;
    a._bytes = bytes;
    a._v6 = true;
    return a;
  }

  any_address any_address::v4_any() { return any_address(); }

  any_address any_address::v6_any()
  {
    any_address a;
    a._v6 = true;
    return a;
  }

  fc::optional<address> any_address::to_legacy()const
  {
    if( _v6 )
      return fc::optional<address>();
    return address( to_v4_uint() );
  }

  uint32_t any_address::to_v4_uint()const
  {
    FC_ASSERT( !_v6, "${a} is an IPv6 address", ("a", to_string()) );
    return v4( _bytes[0], _bytes[1], _bytes[2], _bytes[3] );
  }

  any_address::v6_bytes_type any_address::to_v6_bytes()const
  {
    if( _v6 )
      return _bytes;
    v6_bytes_type mapped;
    mapped.fill(0);
    mapped[10] = 0xff;
    mapped[11] = 0xff;
    std::memcpy( mapped.data() + 12, _bytes.data(), 4 );
    return mapped;
  }

  std::string any_address::to_string()const
  {
    if( !_v6 )
      return boost::asio::ip::address_v4( to_v4_uint() ).to_string();
    boost::asio::ip::address_v6::bytes_type bytes;
    std::memcpy( bytes.data(), _bytes.data(), bytes.size() );
    return boost::asio::ip::address_v6( bytes ).to_string();
  }

  bool any_address::is_unspecified()const
  {
    for( uint8_t b : _bytes )
      if( b )
        return false;
    return true;
  }

  bool any_address::is_loopback()const
  {
    if( !_v6 )
      return _bytes[0] == 127;
    for( size_t i = 0; i < 15; ++i )
      if( _bytes[i] )
        return false;
    return _bytes[15] == 1;
  }

  bool any_address::is_private()const
  {
    if( _v6 )
      return (_bytes[0] & 0xfe) == 0xfc;
    const uint32_t a = to_v4_uint();
    return in_v4_range( a, v4(10,0,0,0), 8 ) ||
           in_v4_range( a, v4(172,16,0,0), 12 ) ||
           in_v4_range( a, v4(192,168,0,0), 16 );
  }

  bool any_address::is_shared()const
  {
    return !_v6 && in_v4_range( to_v4_uint(), v4(100,64,0,0), 10 );
  }

  bool any_address::is_link_local()const
  {
    if( _v6 )
      return _bytes[0] == 0xfe && (_bytes[1] & 0xc0) == 0x80;
    return in_v4_range( to_v4_uint(), v4(169,254,0,0), 16 );
  }

  bool any_address::is_multicast()const
  {
    if( _v6 )
      return _bytes[0] == 0xff;
    return in_v4_range( to_v4_uint(), v4(224,0,0,0), 4 );
  }

  bool any_address::is_nat64()const
  {
    if( !_v6 )
      return false;
    // 64:ff9b::/96, the well-known prefix
    static const uint8_t well_known[12] = { 0x00,0x64, 0xff,0x9b, 0,0, 0,0, 0,0, 0,0 };
    if( std::memcmp( _bytes.data(), well_known, sizeof(well_known) ) == 0 )
      return true;
    // 64:ff9b:1::/48, for local use
    static const uint8_t local_use[6] = { 0x00,0x64, 0xff,0x9b, 0x00,0x01 };
    return std::memcmp( _bytes.data(), local_use, sizeof(local_use) ) == 0;
  }

  bool any_address::is_documentation()const
  {
    if( _v6 )
      return _bytes[0] == 0x20 && _bytes[1] == 0x01 && _bytes[2] == 0x0d && _bytes[3] == 0xb8;
    const uint32_t a = to_v4_uint();
    return in_v4_range( a, v4(192,0,2,0), 24 ) ||
           in_v4_range( a, v4(198,51,100,0), 24 ) ||
           in_v4_range( a, v4(203,0,113,0), 24 );
  }

  bool any_address::is_public()const
  {
    if( _v6 )
      return (_bytes[0] & 0xe0) == 0x20 && !is_nat64() && !is_documentation();
    return !( is_unspecified() || in_v4_range( to_v4_uint(), v4(0,0,0,0), 8 ) || is_loopback() ||
              is_private() || is_shared() || is_link_local() || is_multicast() || is_documentation() ||
              in_v4_range( to_v4_uint(), v4(240,0,0,0), 4 ) );
  }

  bool operator==( const any_address& a, const any_address& b )
  {
    return a._v6 == b._v6 && a._bytes == b._bytes;
  }
  bool operator!=( const any_address& a, const any_address& b )
  {
    return !(a == b);
  }
  bool operator< ( const any_address& a, const any_address& b )
  {
    if( a._v6 != b._v6 )
      return !a._v6;
    return a._bytes < b._bytes;
  }

  size_t any_address::hash()const
  {
    char buffer[17];
    buffer[0] = _v6 ? 6 : 4;
    std::memcpy( buffer + 1, _bytes.data(), _bytes.size() );
    return fc::city_hash_size_t( buffer, sizeof(buffer) );
  }


  any_endpoint::any_endpoint()
  : _port(0)
  {}

  any_endpoint::any_endpoint( const any_address& a, uint16_t p )
  : _address(a), _port(p)
  {}

  any_endpoint::any_endpoint( const endpoint& v4 )
  : _address(v4.get_address()), _port(v4.port())
  {}

  any_endpoint any_endpoint::from_string( const std::string& s )
  {
    try
    {
      std::string host;
      std::string port;
      if( !s.empty() && s[0] == '[' )
      {
        const auto close = s.find( ']' );
        FC_ASSERT( close != std::string::npos && close + 1 < s.size() && s[close + 1] == ':',
                   "expected [IPv6 address]:port" );
        host = s.substr( 1, close - 1 );
        port = s.substr( close + 2 );
      }
      else
      {
        const auto colon = s.find( ':' );
        FC_ASSERT( colon != std::string::npos, "expected address:port" );
        FC_ASSERT( s.find( ':', colon + 1 ) == std::string::npos,
                   "an IPv6 address must be in brackets: [address]:port" );
        host = s.substr( 0, colon );
        port = s.substr( colon + 1 );
      }
      FC_ASSERT( !port.empty() && port.size() <= 5 &&
                 port.find_first_not_of( "0123456789" ) == std::string::npos, "bad port" );
      const unsigned long port_number = std::stoul( port );
      FC_ASSERT( port_number <= 65535, "bad port" );
      return any_endpoint( any_address( host ), uint16_t(port_number) );
    }
    FC_RETHROW_EXCEPTIONS( warn, "error converting ${s} to an IP endpoint", ("s", s) )
  }

  std::string any_endpoint::to_string()const
  {
    if( _address.is_v6() )
      return "[" + _address.to_string() + "]:" + std::to_string( _port );
    return _address.to_string() + ":" + std::to_string( _port );
  }

  fc::optional<endpoint> any_endpoint::to_legacy()const
  {
    const auto v4 = _address.to_legacy();
    if( !v4 )
      return fc::optional<endpoint>();
    return endpoint( *v4, _port );
  }

  bool operator==( const any_endpoint& a, const any_endpoint& b )
  {
    return a._port == b._port && a._address == b._address;
  }
  bool operator!=( const any_endpoint& a, const any_endpoint& b )
  {
    return !(a == b);
  }
  bool operator< ( const any_endpoint& a, const any_endpoint& b )
  {
    return a._address < b._address || (a._address == b._address && a._port < b._port);
  }

  size_t any_endpoint::hash()const
  {
    return _address.hash() * 31 + _port;
  }

} // namespace ip

  void to_variant( const ip::any_address& var, variant& vo, uint32_t )
  {
    vo = var.to_string();
  }
  void from_variant( const variant& var, ip::any_address& vo, uint32_t )
  {
    vo = ip::any_address( var.as_string() );
  }
  void to_variant( const ip::any_endpoint& var, variant& vo, uint32_t )
  {
    vo = var.to_string();
  }
  void from_variant( const variant& var, ip::any_endpoint& vo, uint32_t )
  {
    vo = ip::any_endpoint::from_string( var.as_string() );
  }

} // namespace fc
