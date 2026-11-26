#pragma once
/**
 * IP addresses and endpoints of either family, IPv4 or IPv6.
 *
 * fc::ip::address and fc::ip::endpoint hold an IPv4 address only, and they are part of
 * the wire format of existing messages, so they stay as they are. any_address and
 * any_endpoint are separate types for code that has to handle IPv6 too. They convert from
 * the IPv4 types implicitly and back only explicitly, with to_legacy(), which has no
 * result for an IPv6 address: an IPv6 address cannot end up in an IPv4-only structure by
 * accident.
 *
 * An IPv4-mapped IPv6 address (::ffff:a.b.c.d), which a dual-stack socket reports for an
 * IPv4 peer, is stored as the IPv4 address a.b.c.d.
 */
#include <fc/network/ip.hpp>
#include <fc/optional.hpp>
#include <fc/io/raw_fwd.hpp>
#include <fc/reflect/reflect.hpp>
#include <fc/exception/exception.hpp>

#include <array>
#include <cstdint>
#include <string>

namespace fc {

  namespace ip {

    class any_address
    {
      public:
        typedef std::array<uint8_t, 16> v6_bytes_type;

        /// 0.0.0.0
        any_address();
        /// an IPv4 address
        any_address( const address& v4 );
        /// "1.2.3.4" or "2001:db8::1", without brackets
        explicit any_address( const std::string& s );

        static any_address from_v4_uint( uint32_t v4 );
        /// the address in network byte order; an IPv4-mapped address becomes IPv4
        static any_address from_v6_bytes( const v6_bytes_type& bytes );

        /// 0.0.0.0
        static any_address v4_any();
        /// ::
        static any_address v6_any();

        bool is_v4()const { return !_v6; }
        bool is_v6()const { return _v6; }

        /// the IPv4 address, or nothing for an IPv6 address
        fc::optional<address> to_legacy()const;
        /// the IPv4 address as a number; throws for an IPv6 address
        uint32_t to_v4_uint()const;
        /// the IPv6 address in network byte order; an IPv4 address as IPv4-mapped
        v6_bytes_type to_v6_bytes()const;

        std::string to_string()const;

        /// 0.0.0.0, ::
        bool is_unspecified()const;
        /// 127.0.0.0/8, ::1
        bool is_loopback()const;
        /// 10.0.0.0/8, 172.16.0.0/12, 192.168.0.0/16, fc00::/7 (unique local)
        bool is_private()const;
        /// 100.64.0.0/10, the shared address space of carrier-grade NAT
        bool is_shared()const;
        /// 169.254.0.0/16, fe80::/10
        bool is_link_local()const;
        /// 224.0.0.0/4, ff00::/8
        bool is_multicast()const;
        /// 64:ff9b::/96 and 64:ff9b:1::/48: an IPv4 address translated by NAT64
        bool is_nat64()const;
        /// 192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24, 2001:db8::/32
        bool is_documentation()const;
        /**
         * Can be reached from the internet: IPv4 outside the ranges above, IPv6 in the
         * global unicast range 2000::/3 outside NAT64 and documentation prefixes.
         */
        bool is_public()const;

        friend bool operator==( const any_address& a, const any_address& b );
        friend bool operator!=( const any_address& a, const any_address& b );
        /// IPv4 sorts before IPv6
        friend bool operator< ( const any_address& a, const any_address& b );

        size_t hash()const;

      private:
        /// IPv4: the first 4 bytes, the rest zero; IPv6: all 16
        v6_bytes_type _bytes;
        bool          _v6;
    };

    class any_endpoint
    {
      public:
        any_endpoint();
        any_endpoint( const any_address& a, uint16_t p = 0 );
        /// an IPv4 endpoint
        any_endpoint( const endpoint& v4 );

        /// "1.2.3.4:1776" or "[2001:db8::1]:1776"
        static any_endpoint from_string( const std::string& s );
        /// "1.2.3.4:1776" or "[2001:db8::1]:1776"
        std::string to_string()const;

        const any_address& get_address()const { return _address; }
        uint16_t           port()const { return _port; }
        void               set_port( uint16_t p ) { _port = p; }

        bool is_v4()const { return _address.is_v4(); }
        bool is_v6()const { return _address.is_v6(); }

        /// the IPv4 endpoint, or nothing for an IPv6 endpoint
        fc::optional<endpoint> to_legacy()const;

        friend bool operator==( const any_endpoint& a, const any_endpoint& b );
        friend bool operator!=( const any_endpoint& a, const any_endpoint& b );
        friend bool operator< ( const any_endpoint& a, const any_endpoint& b );

        size_t hash()const;

      private:
        any_address _address;
        uint16_t    _port;
    };

  } // namespace ip

  class variant;
  void to_variant( const ip::any_address& var, variant& vo, uint32_t _max_depth = 1 );
  void from_variant( const variant& var, ip::any_address& vo, uint32_t _max_depth = 1 );
  void to_variant( const ip::any_endpoint& var, variant& vo, uint32_t _max_depth = 1 );
  void from_variant( const variant& var, ip::any_endpoint& vo, uint32_t _max_depth = 1 );

  namespace raw
  {
    /// one byte for the family, 4 or 6, then 4 or 16 bytes of the address
    template<typename Stream>
    inline void pack( Stream& s, const ip::any_address& v, uint32_t _max_depth )
    {
       FC_ASSERT( _max_depth > 0 );
       const uint8_t family = v.is_v6() ? 6 : 4;
       s.write( (const char*)&family, 1 );
       if( v.is_v6() )
       {
          const auto bytes = v.to_v6_bytes();
          s.write( (const char*)bytes.data(), bytes.size() );
       }
       else
       {
          const uint32_t v4 = v.to_v4_uint();
          const uint8_t bytes[4] = { uint8_t(v4 >> 24), uint8_t(v4 >> 16), uint8_t(v4 >> 8), uint8_t(v4) };
          s.write( (const char*)bytes, 4 );
       }
    }
    template<typename Stream>
    inline void unpack( Stream& s, ip::any_address& v, uint32_t _max_depth )
    {
       FC_ASSERT( _max_depth > 0 );
       uint8_t family = 0;
       s.read( (char*)&family, 1 );
       if( family == 6 )
       {
          ip::any_address::v6_bytes_type bytes;
          s.read( (char*)bytes.data(), bytes.size() );
          v = ip::any_address::from_v6_bytes( bytes );
       }
       else
       {
          FC_ASSERT( family == 4, "unknown address family ${f}", ("f", family) );
          uint8_t bytes[4];
          s.read( (char*)bytes, 4 );
          v = ip::any_address::from_v4_uint( (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) |
                                             (uint32_t(bytes[2]) << 8) | uint32_t(bytes[3]) );
       }
    }

    template<typename Stream>
    inline void pack( Stream& s, const ip::any_endpoint& v, uint32_t _max_depth )
    {
       FC_ASSERT( _max_depth > 0 );
       --_max_depth;
       fc::raw::pack( s, v.get_address(), _max_depth );
       fc::raw::pack( s, v.port(), _max_depth );
    }
    template<typename Stream>
    inline void unpack( Stream& s, ip::any_endpoint& v, uint32_t _max_depth )
    {
       FC_ASSERT( _max_depth > 0 );
       --_max_depth;
       ip::any_address a;
       uint16_t p;
       fc::raw::unpack( s, a, _max_depth );
       fc::raw::unpack( s, p, _max_depth );
       v = ip::any_endpoint( a, p );
    }
  } // namespace raw

} // namespace fc

FC_REFLECT_TYPENAME( fc::ip::any_address )
FC_REFLECT_TYPENAME( fc::ip::any_endpoint )

namespace std
{
    template<>
    struct hash<fc::ip::any_address>
    {
       size_t operator()( const fc::ip::any_address& a )const { return a.hash(); }
    };
    template<>
    struct hash<fc::ip::any_endpoint>
    {
       size_t operator()( const fc::ip::any_endpoint& e )const { return e.hash(); }
    };
}
