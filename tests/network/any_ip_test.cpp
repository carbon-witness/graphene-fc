#include <boost/test/unit_test.hpp>

#include <fc/network/any_ip.hpp>
#include <fc/io/raw.hpp>
#include <fc/variant.hpp>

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

BOOST_AUTO_TEST_SUITE_END()
