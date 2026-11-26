#pragma once
// Conversions between fc::ip::any_address/any_endpoint and boost::asio, for the sources
// of fc only.
#include <fc/network/any_ip.hpp>

#include <boost/asio/ip/address.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <cstring>

namespace fc { namespace detail {

  inline ip::any_address from_asio( const boost::asio::ip::address& a )
  {
    if( a.is_v4() )
      return ip::any_address::from_v4_uint( a.to_v4().to_uint() );
    const auto bytes = a.to_v6().to_bytes();
    ip::any_address::v6_bytes_type out;
    std::memcpy( out.data(), bytes.data(), out.size() );
    return ip::any_address::from_v6_bytes( out );
  }

  inline ip::any_endpoint from_asio( const boost::asio::ip::tcp::endpoint& ep )
  {
    return ip::any_endpoint( from_asio( ep.address() ), ep.port() );
  }

  inline boost::asio::ip::address to_asio( const ip::any_address& a )
  {
    if( a.is_v4() )
      return boost::asio::ip::address_v4( a.to_v4_uint() );
    const auto bytes = a.to_v6_bytes();
    boost::asio::ip::address_v6::bytes_type out;
    std::memcpy( out.data(), bytes.data(), out.size() );
    return boost::asio::ip::address_v6( out );
  }

  inline boost::asio::ip::tcp::endpoint to_asio( const ip::any_endpoint& ep )
  {
    return boost::asio::ip::tcp::endpoint( to_asio( ep.get_address() ), ep.port() );
  }

} } // namespace fc::detail
