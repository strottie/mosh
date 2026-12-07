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

static bool check_sequence( const char* name, const std::string& sequence )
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
  if ( response != "\033[1;4R" ) {
    std::fprintf( stderr, "%s: expected cursor column 4, got response %s\n", name, response.c_str() );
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
  return arrow && heart ? 0 : 1;
}
