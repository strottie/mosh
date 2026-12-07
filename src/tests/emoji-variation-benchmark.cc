/*
 * Manual emulator and display microbenchmark; see README.md for build and use.
 * This does not measure network transport or the frontend overlay.
 */
#include <chrono>
#include <clocale>
#include <cstdio>
#include <string>

#include "src/terminal/parser.h"
#include "src/terminal/terminal.h"

int main( int argc, char** argv )
{
  if ( argc != 2 || !std::setlocale( LC_CTYPE, "" ) ) {
    return 1;
  }
  const std::string input = *argv[1] == 'e' ? "A\xe2\x9e\xa1\xef\xb8\x8f" : "ordinary-text-1234";
  Terminal::Emulator terminal( 80, 24 );
  Parser::UTF8Parser parser;
  Parser::Actions actions;
  Terminal::Display display( false );
  Terminal::Framebuffer previous = terminal.get_fb();
  size_t changed_bytes = 0, idle_bytes = 0;
  const auto start = std::chrono::steady_clock::now();
  for ( int frame = 0; frame < 1000000; ++frame ) {
    for ( char c : input ) {
      parser.input( c, actions );
      for ( const auto& action : actions ) {
        action->act_on_terminal( &terminal );
      }
      actions.clear();
    }
    changed_bytes += display.new_frame( true, previous, terminal.get_fb() ).size();
    previous = terminal.get_fb();
    idle_bytes += display.new_frame( true, previous, terminal.get_fb() ).size();
  }
  const auto elapsed = std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count();
  std::printf( "%s: %.3f s, changed %zu bytes, idle %zu bytes\n", argv[1], elapsed, changed_bytes, idle_bytes );
}
