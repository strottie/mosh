/*
 * Test the terminal's response to a cursor position query after printing
 * an emoji-presentation variation sequence. This avoids depending on the
 * outer terminal's interpretation of emoji widths.
 */
#include <clocale>
#include <cstdio>
#include <cwchar>
#include <string>

#include "src/terminal/parser.h"
#include "src/terminal/terminal.h"

static void feed( Terminal::Emulator& terminal, Parser::UTF8Parser& parser, const std::string& input )
{
  Parser::Actions actions;
  for ( char c : input ) {
    parser.input( c, actions );
    for ( const auto& action : actions ) {
      action->act_on_terminal( &terminal );
    }
    actions.clear();
  }
}

static bool check_sequence( const char* name, const std::string& sequence,
                            const std::string& expected = "\033[1;4R" )
{
  Terminal::Emulator terminal( 80, 24 );
  Parser::UTF8Parser parser;
  Parser::Actions actions;
  const std::string input = sequence + "X\033[6n";
  for ( char c : input ) {
    parser.input( c, actions );
    for ( const auto& action : actions ) {
      action->act_on_terminal( &terminal );
    }
    actions.clear();
  }

  const std::string response = terminal.read_octets_to_host();
  if ( response != expected ) {
    std::fprintf( stderr, "%s: expected %s, got %s\n", name, expected.c_str(), response.c_str() );
    return false;
  }
  return true;
}

static bool check_incremental_redraw()
{
  Terminal::Emulator server( 80, 24 ), client( 80, 24 );
  Parser::UTF8Parser server_parser, client_parser;
  Terminal::Display display( false );
  Terminal::Framebuffer previous = server.get_fb();
  feed( server, server_parser, "\xe2\x9e\xa1" );
  feed( client, client_parser, display.new_frame( true, previous, server.get_fb() ) );
  previous = server.get_fb();
  feed( server, server_parser, "\xef\xb8\x8fX" );
  feed( client, client_parser, display.new_frame( true, previous, server.get_fb() ) );
  std::string s, c;
  for ( int col = 0; col < 4; ++col ) {
    server.get_fb().get_cell( 0, col )->print_grapheme( s );
    client.get_fb().get_cell( 0, col )->print_grapheme( c );
  }
  if ( s != c || server.get_fb().ds.get_cursor_col() != client.get_fb().ds.get_cursor_col() ) {
    std::fprintf( stderr, "incremental redraw diverged between server and client\n" );
    return false;
  }
  return true;
}

static bool check_no_wrap_edge()
{
  Terminal::Emulator terminal( 80, 24 );
  Parser::UTF8Parser parser;
  feed( terminal, parser, "\033[?7l\033[80G\xe2\x9e\xa1\xef\xb8\x8f" );
  if ( !terminal.get_fb().get_cell( 0, 79 )->get_wide() ) {
    std::fprintf( stderr, "no-wrap right-edge emoji was not wide\n" );
    return false;
  }
  return true;
}

int main()
{
  if ( !std::setlocale( LC_CTYPE, "" ) || wcwidth( L'\u27a1' ) != 1 || wcwidth( L'\u2764' ) != 1
       || wcwidth( L'\ufe0f' ) != 0 ) {
    std::fprintf( stderr, "SKIP: requires a UTF-8 locale with narrow arrow and heart and zero-width FE0F\n" );
    return 77;
  }

  const bool arrow = check_sequence( "arrow U+27A1 U+FE0F", "\xe2\x9e\xa1\xef\xb8\x8f" );
  const bool heart = check_sequence( "heart U+2764 U+FE0F", "\xe2\x9d\xa4\xef\xb8\x8f" );
  const bool edge = check_sequence( "arrow at right edge", "\033[80G\xe2\x9e\xa1\xef\xb8\x8f", "\033[2;4R" );
  const bool penultimate = check_sequence( "arrow at penultimate column",
                                            "\033[79G\xe2\x9e\xa1\xef\xb8\x8f", "\033[2;2R" );
  const bool unsupported = check_sequence( "unsupported A with FE0F", "A\xef\xb8\x8f", "\033[1;3R" );
  const bool text = check_sequence( "text selector", "\xe2\x9e\xa1\xef\xb8\x8e", "\033[1;3R" );
  const bool interrupted = check_sequence( "intervening combining mark",
                                            "\xe2\x9e\xa1\xcc\x81\xef\xb8\x8f", "\033[1;3R" );
  const bool wide = wcwidth( L'\u231a' ) != 2
                    || check_sequence( "already wide watch", "\xe2\x8c\x9a\xef\xb8\x8f" );
  const bool redraw = check_incremental_redraw();
  const bool no_wrap = check_no_wrap_edge();
  return arrow && heart && edge && penultimate && unsupported && text && interrupted && wide && redraw && no_wrap
           ? 0 : 1;
}
