#pragma once
#include <fc/fwd.hpp>
#include <fc/io/iostream.hpp>
#include <fc/time.hpp>

namespace fc {
  namespace ip { class endpoint; class any_endpoint; }

  class tcp_socket_io_hooks;

  class tcp_socket : public virtual iostream
  {
    public:
      tcp_socket();
      ~tcp_socket();

      void     connect_to( const fc::ip::endpoint& remote_endpoint );
      void     bind( const fc::ip::endpoint& local_endpoint );
      void     enable_keep_alives(const fc::microseconds& interval);
      void set_io_hooks(tcp_socket_io_hooks* new_hooks);
      void set_reuse_address(bool enable = true); // set SO_REUSEADDR
      /// IPv4 only: throw for a socket connected over IPv6, use remote_any_endpoint() there
      fc::ip::endpoint remote_endpoint() const;
      fc::ip::endpoint local_endpoint() const;

      /// @name Either address family
      /// The socket is opened for the family of the endpoint; an IPv4-mapped address that
      /// a dual-stack socket reports for an IPv4 peer comes back as IPv4.
      /// @{
      void     connect_to( const fc::ip::any_endpoint& remote_endpoint );
      void     bind( const fc::ip::any_endpoint& local_endpoint );
      /// opens a socket of the family of the endpoint (open() opens an IPv4 socket)
      void     open_for( const fc::ip::any_endpoint& endpoint );
      fc::ip::any_endpoint remote_any_endpoint() const;
      fc::ip::any_endpoint local_any_endpoint() const;
      /// @}

      using istream::get;
      void get( char& c )
      {
          read( &c, 1 );
      }


      /// istream interface
      /// @{
      virtual size_t   readsome( char* buffer, size_t max );
      virtual size_t   readsome(const std::shared_ptr<char>& buffer, size_t max, size_t offset);
      virtual bool     eof()const;
      /// @}

      /// ostream interface
      /// @{
      virtual size_t   writesome( const char* buffer, size_t len );
      virtual size_t   writesome(const std::shared_ptr<const char>& buffer, size_t len, size_t offset);
      virtual void     flush();
      virtual void     close();
      /// @}

      void open();
      bool   is_open()const;

    private:
      friend class tcp_server;
      class impl;
      #ifdef _WIN64
      fc::fwd<impl,0xd0> my;
      #else
      fc::fwd<impl,0x88> my;
      #endif
  };
  typedef std::shared_ptr<tcp_socket> tcp_socket_ptr;


  class tcp_server
  {
    public:
      tcp_server();
      ~tcp_server();

      void     close();
      void     accept( tcp_socket& s );
      void     set_reuse_address(bool enable = true); // set SO_REUSEADDR, call before listen
      void     listen( uint16_t port );
      void     listen( const fc::ip::endpoint& ep );
      /**
       * Listens on an IPv4 or an IPv6 endpoint. An IPv6 socket accepts IPv4 connections too
       * (on [::] they arrive as IPv4-mapped addresses and are reported as IPv4), unless
       * v6_only is set. Throws if the system has no IPv6.
       */
      void     listen( const fc::ip::any_endpoint& ep, bool v6_only = false );
      /// IPv4 only; on [::] returns 0.0.0.0 with the port; use get_local_any_endpoint()
      fc::ip::endpoint get_local_endpoint() const;
      fc::ip::any_endpoint get_local_any_endpoint() const;
      uint16_t get_port()const;
    private:
      // non copyable
      tcp_server( const tcp_server& );
      tcp_server& operator=(const tcp_server& s );

      class impl;
      impl* my;
  };

} // namesapce fc

