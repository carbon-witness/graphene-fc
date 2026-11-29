#include <boost/test/unit_test.hpp>

#include <fc/network/any_ip.hpp>
#include <fc/io/raw.hpp>
#include <fc/variant.hpp>
#include <fc/network/tcp_socket.hpp>
#include <fc/network/resolve.hpp>
#include <fc/network/local_address.hpp>
#include <fc/thread/thread.hpp>

#include <unordered_set>

using fc::ip::any_address;
using fc::ip::any_endpoint;

BOOST_AUTO_TEST_SUITE(any_ip_tests)

BOOST_AUTO_TEST_CASE(parse_and_print)
{
   BOOST_CHECK_EQUAL( any_address("1.2.3.4").to_string(), "1.2.3.4" );
   BOOST_CHECK( any_address("1.2.3.4").is_v4() );
   BOOST_CHECK_EQUAL( any_address("2a09:5302:ffff::d5a").to_string(), "2a09:5302:ffff::d5a" );
   BOOST_CHECK( any_address("2a09:5302:ffff::d5a").is_v6() );

   BOOST_CHECK_EQUAL( any_endpoint::from_string("85.209.2.132:1776").to_string(), "85.209.2.132:1776" );
   const auto ep6 = any_endpoint::from_string("[2a09:5302:ffff::d5a]:1776");
   BOOST_CHECK( ep6.is_v6() );
   BOOST_CHECK_EQUAL( ep6.port(), 1776 );
   BOOST_CHECK_EQUAL( ep6.to_string(), "[2a09:5302:ffff::d5a]:1776" );
   BOOST_CHECK_EQUAL( any_endpoint::from_string("[::]:1776").to_string(), "[::]:1776" );

   BOOST_CHECK_THROW( any_endpoint::from_string("2a09:5302:ffff::d5a:1776"), fc::exception );
   BOOST_CHECK_THROW( any_endpoint::from_string("[2a09::1]1776"), fc::exception );
   BOOST_CHECK_THROW( any_endpoint::from_string("1.2.3.4"), fc::exception );
   BOOST_CHECK_THROW( any_endpoint::from_string("1.2.3.4:70000"), fc::exception );
   BOOST_CHECK_THROW( any_endpoint::from_string("1.2.3.4:-1"), fc::exception );
   BOOST_CHECK_THROW( any_endpoint::from_string("1.2.3.4:"), fc::exception );
   BOOST_CHECK_THROW( any_endpoint::from_string("seed.graphene.fans:1776"), fc::exception );
}

BOOST_AUTO_TEST_CASE(v4_mapped_is_v4)
{
   const any_address mapped("::ffff:1.2.3.4");
   BOOST_CHECK( mapped.is_v4() );
   BOOST_CHECK( mapped == any_address("1.2.3.4") );
   BOOST_CHECK_EQUAL( any_endpoint::from_string("[::ffff:1.2.3.4]:1776").to_string(), "1.2.3.4:1776" );
}

BOOST_AUTO_TEST_CASE(legacy_conversion)
{
   const fc::ip::endpoint legacy = fc::ip::endpoint::from_string("1.2.3.4:1776");
   const any_endpoint from_legacy = legacy;
   BOOST_CHECK_EQUAL( from_legacy.to_string(), "1.2.3.4:1776" );
   BOOST_REQUIRE( from_legacy.to_legacy() );
   BOOST_CHECK( *from_legacy.to_legacy() == legacy );
   BOOST_CHECK( !any_endpoint::from_string("[2001:db8::1]:1776").to_legacy() );
   BOOST_CHECK( !any_address("2001:db8::1").to_legacy() );
   BOOST_CHECK_THROW( any_address("2001:db8::1").to_v4_uint(), fc::exception );
}

BOOST_AUTO_TEST_CASE(classification)
{
   BOOST_CHECK( any_address("0.0.0.0").is_unspecified() );
   BOOST_CHECK( any_address("::").is_unspecified() );
   BOOST_CHECK( any_address("127.0.0.1").is_loopback() );
   BOOST_CHECK( any_address("::1").is_loopback() );
   BOOST_CHECK( any_address("10.1.2.3").is_private() );
   BOOST_CHECK( any_address("172.17.0.1").is_private() );
   BOOST_CHECK( any_address("192.168.153.1").is_private() );
   BOOST_CHECK( any_address("fd15:4ba5:5a2b:1008::1").is_private() );
   BOOST_CHECK( any_address("100.64.0.1").is_shared() );
   BOOST_CHECK( any_address("169.254.1.1").is_link_local() );
   BOOST_CHECK( any_address("fe80::5054:ff:fec2:1f2e").is_link_local() );
   BOOST_CHECK( any_address("239.1.1.1").is_multicast() );
   BOOST_CHECK( any_address("ff02::2").is_multicast() );
   BOOST_CHECK( any_address("64:ff9b::8b1c:aa07").is_nat64() );
   BOOST_CHECK( any_address("2001:db8::1").is_documentation() );

   BOOST_CHECK( any_address("85.209.2.132").is_public() );
   BOOST_CHECK( any_address("2a09:5302:ffff::d5a").is_public() );
   BOOST_CHECK( any_address("2a12:bec4:1bb0:1404::5e1:7").is_public() );
   for( const char* s : { "0.0.0.0", "127.0.0.1", "10.0.0.1", "172.17.0.1", "192.168.1.1", "100.64.0.1",
                          "169.254.1.1", "224.0.0.1", "192.0.2.1", "240.0.0.1",
                          "::", "::1", "fd00::1", "fe80::1", "ff02::1", "64:ff9b::1.2.3.4", "2001:db8::1" } )
      BOOST_CHECK_MESSAGE( !any_address(s).is_public(), s );
}

BOOST_AUTO_TEST_CASE(ordering_and_hash)
{
   const any_endpoint a = any_endpoint::from_string("1.2.3.4:1776");
   const any_endpoint b = any_endpoint::from_string("1.2.3.4:1777");
   const any_endpoint c = any_endpoint::from_string("[::1]:1776");
   BOOST_CHECK( a < b );
   BOOST_CHECK( b < c ); // IPv4 sorts before IPv6
   BOOST_CHECK( !(c < a) );
   // 0.0.0.0 and :: are different addresses
   BOOST_CHECK( any_address::v4_any() != any_address::v6_any() );

   std::unordered_set<any_endpoint> set{ a, b, c, any_endpoint::from_string("[::ffff:1.2.3.4]:1776") };
   BOOST_CHECK_EQUAL( set.size(), 3u );
}

BOOST_AUTO_TEST_CASE(raw_round_trip)
{
   for( const char* s : { "1.2.3.4:1776", "[2a09:5302:ffff::d5a]:1776", "[::]:0" } )
   {
      const any_endpoint ep = any_endpoint::from_string(s);
      const std::vector<char> packed = fc::raw::pack( ep );
      BOOST_CHECK_EQUAL( packed.size(), ep.is_v6() ? 1u + 16 + 2 : 1u + 4 + 2 );
      BOOST_CHECK( fc::raw::unpack<any_endpoint>( packed ) == ep );
   }
   // the address bytes are in network order, after the family byte
   const std::vector<char> packed = fc::raw::pack( any_address("1.2.3.4") );
   BOOST_REQUIRE_EQUAL( packed.size(), 5u );
   BOOST_CHECK_EQUAL( packed[0], 4 );
   BOOST_CHECK_EQUAL( packed[1], 1 );
   BOOST_CHECK_EQUAL( packed[4], 4 );

   std::vector<char> bad_family = packed;
   bad_family[0] = 5;
   BOOST_CHECK_THROW( fc::raw::unpack<any_address>( bad_family ), fc::exception );
}

BOOST_AUTO_TEST_CASE(variant_round_trip)
{
   const any_endpoint ep = any_endpoint::from_string("[2a09:5302:ffff::d5a]:1776");
   fc::variant v( ep, 1 );
   BOOST_CHECK_EQUAL( v.as_string(), "[2a09:5302:ffff::d5a]:1776" );
   BOOST_CHECK( v.as<any_endpoint>(1) == ep );
}

namespace {
   // Accepts one connection on the server and connects to it; returns the remote endpoint
   // seen by the server and the local endpoint of the client
   std::pair<any_endpoint, any_endpoint> connect_once( fc::tcp_server& server, const any_endpoint& target )
   {
      fc::tcp_socket accepted;
      fc::future<void> accepting = fc::async( [&]{ server.accept( accepted ); } );
      fc::tcp_socket client;
      client.connect_to( target );
      accepting.wait();
      return { accepted.remote_any_endpoint(), client.local_any_endpoint() };
   }

   bool have_ipv6_loopback()
   {
      try
      {
         fc::tcp_server probe;
         probe.listen( any_endpoint::from_string("[::1]:0"), true );
         return true;
      }
      catch( const fc::exception& )
      {
         return false;
      }
   }
}

BOOST_AUTO_TEST_CASE(tcp_ipv4)
{
   fc::tcp_server server;
   server.listen( any_endpoint::from_string("127.0.0.1:0") );
   const any_endpoint local = server.get_local_any_endpoint();
   BOOST_CHECK( local.is_v4() );
   BOOST_CHECK( local.port() != 0 );
   BOOST_CHECK_EQUAL( server.get_local_endpoint().port(), local.port() );

   const auto seen = connect_once( server, local );
   BOOST_CHECK_EQUAL( seen.first.to_string(), seen.second.to_string() );
   BOOST_CHECK( seen.first.is_v4() );
}

BOOST_AUTO_TEST_CASE(tcp_dual_stack)
{
   if( !have_ipv6_loopback() )
   {
      BOOST_TEST_MESSAGE( "no IPv6 on this system, tcp_dual_stack skipped" );
      return;
   }
   fc::tcp_server server;
   server.set_reuse_address();
   server.listen( any_endpoint::from_string("[::]:0") );
   const any_endpoint local = server.get_local_any_endpoint();
   BOOST_CHECK( local.is_v6() );
   BOOST_CHECK( local.get_address().is_unspecified() );
   // the IPv4 view of [::] for old callers
   BOOST_CHECK_EQUAL( std::string(server.get_local_endpoint()), "0.0.0.0:" + std::to_string(local.port()) );

   // an IPv6 client is seen as IPv6
   const auto v6 = connect_once( server, any_endpoint( any_address("::1"), local.port() ) );
   BOOST_CHECK( v6.first.is_v6() );
   BOOST_CHECK_EQUAL( v6.first.to_string(), v6.second.to_string() );

   // an IPv4 client of the same socket is seen as IPv4, not as ::ffff:127.0.0.1
   const auto v4 = connect_once( server, any_endpoint( any_address("127.0.0.1"), local.port() ) );
   BOOST_CHECK( v4.first.is_v4() );
   BOOST_CHECK_EQUAL( v4.first.to_string(), v4.second.to_string() );
}

BOOST_AUTO_TEST_CASE(tcp_v6_only)
{
   if( !have_ipv6_loopback() )
   {
      BOOST_TEST_MESSAGE( "no IPv6 on this system, tcp_v6_only skipped" );
      return;
   }
   fc::tcp_server server;
   server.listen( any_endpoint::from_string("[::]:0"), true );
   const uint16_t port = server.get_local_any_endpoint().port();
   fc::tcp_socket client;
   BOOST_CHECK_THROW( client.connect_to( any_endpoint( any_address("127.0.0.1"), port ) ), fc::exception );
}

BOOST_AUTO_TEST_CASE(tcp_family_mismatch)
{
   fc::tcp_socket sock;
   sock.open(); // IPv4
   BOOST_CHECK_THROW( sock.bind( any_endpoint::from_string("[::1]:0") ), fc::exception );
   // the legacy accessors refuse an IPv6 endpoint instead of returning a wrong one
   if( have_ipv6_loopback() )
   {
      fc::tcp_socket v6;
      v6.bind( any_endpoint::from_string("[::1]:0") );
      BOOST_CHECK( v6.local_any_endpoint().is_v6() );
      BOOST_CHECK_THROW( v6.local_endpoint(), fc::exception );
   }
}

BOOST_AUTO_TEST_CASE(resolve_literals)
{
   const auto v4 = fc::resolve_any( "127.0.0.1", 1776 );
   BOOST_REQUIRE_EQUAL( v4.size(), 1u );
   BOOST_CHECK_EQUAL( v4[0].to_string(), "127.0.0.1:1776" );
   const auto v6 = fc::resolve_any( "::1", 1776 );
   BOOST_REQUIRE_EQUAL( v6.size(), 1u );
   BOOST_CHECK_EQUAL( v6[0].to_string(), "[::1]:1776" );
   // the IPv4-only resolver skips IPv6 results, as old nodes do
   BOOST_CHECK( fc::resolve( "::1", 1776 ).empty() );
}

BOOST_AUTO_TEST_CASE(local_address_of_loopback)
{
   const auto v4 = fc::local_address_towards( any_address("127.0.0.1") );
   BOOST_REQUIRE( v4 );
   BOOST_CHECK( v4->is_loopback() );
   if( have_ipv6_loopback() )
   {
      const auto v6 = fc::local_address_towards( any_address("::1") );
      BOOST_REQUIRE( v6 );
      BOOST_CHECK_EQUAL( v6->to_string(), "::1" );
   }
}

BOOST_AUTO_TEST_SUITE_END()
