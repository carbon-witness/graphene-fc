#pragma once
#include <fc/network/any_ip.hpp>
#include <fc/optional.hpp>

namespace fc
{
  /**
   * The address of this host that the system would use as the source of a connection to
   * remote, or nothing if there is no route to it (e.g. remote is IPv6 and the host has no
   * IPv6). Nothing is sent: a UDP socket is connected, which only picks the route.
   *
   * A temporary (privacy) IPv6 address, which changes daily and is meant for outgoing
   * connections only, is replaced by a stable global address of the same interface and /64
   * if there is one. Done on Linux and Windows; elsewhere the system's choice is kept.
   */
  fc::optional<ip::any_address> local_address_towards( const ip::any_address& remote );
}
