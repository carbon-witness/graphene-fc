#include <fc/network/local_address.hpp>
#include <fc/log/logger.hpp>

#include "asio_ip.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fc
{
  namespace
  {
#if defined(__linux__)
    // /proc/net/if_inet6: address (32 hex digits), interface index, prefix length, scope,
    // flags, interface name
    struct linux_ipv6_address
    {
      ip::any_address::v6_bytes_type bytes;
      unsigned interface_index = 0;
      unsigned flags = 0;
    };

    std::vector<linux_ipv6_address> read_linux_ipv6_addresses()
    {
      std::vector<linux_ipv6_address> result;
      std::ifstream file( "/proc/net/if_inet6" );
      std::string line;
      while( std::getline( file, line ) )
      {
        std::istringstream fields( line );
        std::string hex, index, prefix, scope, flags;
        if( !(fields >> hex >> index >> prefix >> scope >> flags) || hex.size() != 32 )
          continue;
        linux_ipv6_address address;
        for( size_t i = 0; i < 16; ++i )
          address.bytes[i] = uint8_t( std::stoul( hex.substr( 2 * i, 2 ), nullptr, 16 ) );
        address.interface_index = unsigned( std::stoul( index, nullptr, 16 ) );
        address.flags = unsigned( std::stoul( flags, nullptr, 16 ) );
        result.push_back( address );
      }
      return result;
    }

    const unsigned ifa_f_temporary = 0x01;
    const unsigned ifa_f_deprecated = 0x20;

    ip::any_address stable_instead_of_temporary( const ip::any_address& chosen )
    {
      try
      {
        const auto chosen_bytes = chosen.to_v6_bytes();
        const auto addresses = read_linux_ipv6_addresses();
        for( const auto& a : addresses )
        {
          if( a.bytes != chosen_bytes )
            continue;
          if( !(a.flags & ifa_f_temporary) )
            return chosen;
          for( const auto& other : addresses )
            if( other.interface_index == a.interface_index &&
                !(other.flags & (ifa_f_temporary | ifa_f_deprecated)) &&
                std::memcmp( other.bytes.data(), a.bytes.data(), 8 ) == 0 &&
                ip::any_address::from_v6_bytes( other.bytes ).is_public() )
              return ip::any_address::from_v6_bytes( other.bytes );
          return chosen;
        }
      }
      catch( ... )
      {
      }
      return chosen;
    }
#endif
  }

  fc::optional<ip::any_address> local_address_towards( const ip::any_address& remote )
  {
    try
    {
      boost::asio::io_context io;
      boost::asio::ip::udp::socket socket( io );
      const auto target = detail::to_asio( remote );
      socket.connect( boost::asio::ip::udp::endpoint( target, 9 ) );
      ip::any_address local = detail::from_asio( socket.local_endpoint().address() );
#if defined(__linux__)
      if( local.is_v6() )
        local = stable_instead_of_temporary( local );
#endif
      return local;
    }
    catch( const std::exception& )
    {
      return fc::optional<ip::any_address>();
    }
  }
}
