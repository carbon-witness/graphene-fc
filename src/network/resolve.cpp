#include <fc/asio.hpp>
#include <fc/network/ip.hpp>
#include <fc/log/logger.hpp>

#include "asio_ip.hpp"

#include <algorithm>

namespace fc
{
  std::vector<fc::ip::endpoint> resolve( const std::string& host, uint16_t port )
  {
    auto ep = fc::asio::tcp::resolve( host, std::to_string(uint64_t(port)) );
    std::vector<fc::ip::endpoint> eps;
    eps.reserve(ep.size());
    for( auto itr = ep.begin(); itr != ep.end(); ++itr )
    {
      if( itr->address().is_v4() )
      {
       eps.push_back( fc::ip::endpoint(itr->address().to_v4().to_uint(), itr->port()) );
      }
      // IPv6: resolve_any()
    }
    return eps;
  }

  std::vector<fc::ip::any_endpoint> resolve_any( const std::string& host, uint16_t port )
  {
    auto ep = fc::asio::tcp::resolve( host, std::to_string(uint64_t(port)) );
    std::vector<fc::ip::any_endpoint> eps;
    eps.reserve(ep.size());
    for( const auto& e : ep )
    {
      const fc::ip::any_endpoint any = detail::from_asio( e );
      if( std::find( eps.begin(), eps.end(), any ) == eps.end() )
        eps.push_back( any );
    }
    return eps;
  }
}
