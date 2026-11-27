#include <fc/network/local_address.hpp>
#include <fc/log/logger.hpp>

#include "asio_ip.hpp"

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#endif

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fc
{
  namespace
  {
    // An IPv6 address of the host, with what tells a temporary (privacy) address from a stable one
    struct host_ipv6_address
    {
      ip::any_address::v6_bytes_type bytes;
      unsigned interface_index = 0;
      bool temporary = false;   // changes daily, meant for outgoing connections only
      bool deprecated = false;  // still valid, but no longer used for new connections
    };

#if defined(__linux__)
    // /proc/net/if_inet6: address (32 hex digits), interface index, prefix length, scope,
    // flags, interface name
    std::vector<host_ipv6_address> read_host_ipv6_addresses()
    {
      const unsigned ifa_f_temporary = 0x01;
      const unsigned ifa_f_deprecated = 0x20;
      std::vector<host_ipv6_address> result;
      std::ifstream file( "/proc/net/if_inet6" );
      std::string line;
      while( std::getline( file, line ) )
      {
        std::istringstream fields( line );
        std::string hex, index, prefix, scope, flags;
        if( !(fields >> hex >> index >> prefix >> scope >> flags) || hex.size() != 32 )
          continue;
        host_ipv6_address address;
        for( size_t i = 0; i < 16; ++i )
          address.bytes[i] = uint8_t( std::stoul( hex.substr( 2 * i, 2 ), nullptr, 16 ) );
        address.interface_index = unsigned( std::stoul( index, nullptr, 16 ) );
        const unsigned f = unsigned( std::stoul( flags, nullptr, 16 ) );
        address.temporary = f & ifa_f_temporary;
        address.deprecated = f & ifa_f_deprecated;
        result.push_back( address );
      }
      return result;
    }
#elif defined(_WIN32)
    // GetAdaptersAddresses: a temporary address has a random interface identifier
    // (IpSuffixOriginRandom); a deprecated one is in IpDadStateDeprecated
    std::vector<host_ipv6_address> read_host_ipv6_addresses()
    {
      std::vector<host_ipv6_address> result;
      const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
      ULONG size = 16 * 1024;
      std::vector<char> buffer;
      ULONG status = ERROR_BUFFER_OVERFLOW;
      for( int attempt = 0; attempt < 3 && status == ERROR_BUFFER_OVERFLOW; ++attempt )
      {
        buffer.resize( size );
        status = GetAdaptersAddresses( AF_INET6, flags, nullptr,
                                       reinterpret_cast<IP_ADAPTER_ADDRESSES*>( buffer.data() ), &size );
      }
      if( status != NO_ERROR )
        return result;
      for( auto adapter = reinterpret_cast<IP_ADAPTER_ADDRESSES*>( buffer.data() ); adapter; adapter = adapter->Next )
        for( auto unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next )
        {
          const sockaddr* sa = unicast->Address.lpSockaddr;
          if( !sa || sa->sa_family != AF_INET6 )
            continue;
          host_ipv6_address address;
          std::memcpy( address.bytes.data(), &reinterpret_cast<const sockaddr_in6*>( sa )->sin6_addr, 16 );
          address.interface_index = adapter->Ipv6IfIndex;
          address.temporary = unicast->SuffixOrigin == IpSuffixOriginRandom;
          address.deprecated = unicast->DadState == IpDadStateDeprecated;
          result.push_back( address );
        }
      return result;
    }
#endif

#if defined(__linux__) || defined(_WIN32)
    ip::any_address stable_instead_of_temporary( const ip::any_address& chosen )
    {
      try
      {
        const auto chosen_bytes = chosen.to_v6_bytes();
        const auto addresses = read_host_ipv6_addresses();
        for( const auto& a : addresses )
        {
          if( a.bytes != chosen_bytes )
            continue;
          if( !a.temporary )
            return chosen;
          for( const auto& other : addresses )
            if( other.interface_index == a.interface_index &&
                !other.temporary && !other.deprecated &&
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
#if defined(__linux__) || defined(_WIN32)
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
