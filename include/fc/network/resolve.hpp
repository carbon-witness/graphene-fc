#pragma once
#include <fc/network/ip.hpp>
#include <fc/network/any_ip.hpp>

namespace fc
{
  /// IPv4 addresses only (A records)
  std::vector<fc::ip::endpoint> resolve( const std::string& host, uint16_t port );
  /// IPv4 and IPv6 addresses (A and AAAA records), without duplicates, in the order of the resolver
  std::vector<fc::ip::any_endpoint> resolve_any( const std::string& host, uint16_t port );
}
