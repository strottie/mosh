# Mosh Tests

## ocb-aes

This is a unit test for the OCB-AES encryption used in mosh, including
Rogaway's OCB implementation and some of mosh's surrounding C++
support code.

## encrypt-decrypt

This is a simple functional test of mosh's implementation of encrypted
messages.

## base64

This tests Mosh's homegrown base64 functionality.  The associated
`genbase64.pl` script is used to independently generate validated test
vectors.

## e2e-test

This is a test framework for end-to-end testing of mosh.  It uses tmux
to invoke mosh in a nicely stable interactive pty, and also uses
tmux's `capture-pane` command to get a dump of the terminal screen
that mosh-client has drawn, neatly getting around Mosh's somewhat
non-deterministic display redraw.

## emoji-variation-width

This test sends an arrow or heart followed by U+FE0F and
`X` to the terminal emulator, then queries the cursor position. It expects
column 4: two cells for the emoji sequence and one for `X`. It requires a
UTF-8 locale in which the two bases are narrow and U+FE0F is zero-width;
otherwise it skips. From `src/tests`, run:

```sh
LC_ALL=en_US.UTF-8 make check TESTS=emoji-variation-width
```

On the baseline, both queries report column 3, confirming a Mosh emulator
width mismatch. A direct-versus-Mosh capture experiment using tmux 3.5a
passed for these sequences, so capture alone did not expose the mismatch
in that environment. The focused test also applies serialized state-sync
updates to a client emulator and compares the screen and cursor after
right-edge drawing, cursor movement, overwriting, and repeated updates,
including a one-column screen. It checks full display repaints as well.
It does not exercise the network, Kitty, or the reported interactive workflow.

The eligible bases in `src/terminal/emoji-variation.h` come from Unicode
17.0's `emoji-variation-sequences.txt`:
<https://www.unicode.org/Public/17.0.0/ucd/emoji/emoji-variation-sequences.txt>.
The Unicode license is in `src/terminal/UNICODE-LICENSE`. To update the table,
select entries marked `FE0F ; emoji style`, sort their base code points, merge
only consecutive values into ranges, update the version and copyright notice,
and compare the expanded ranges with the published entries. Re-run the terminal
and end-to-end regression tests.

### Emoji width validation and microbenchmark

The focused test covers two narrow eligible bases, an already-wide base,
unsupported and text selectors, an intervening mark, the right edge, no-wrap
mode, and an incremental server-to-client display update. A separate
emulator/display probe also compared server and client screen contents and
cursor positions after a split selector at the last and penultimate columns,
bottom-row scrolling, no-wrap, insertion, and overwriting. These probes do not
replace testing an actual terminal. Expanding the table and comparing it with
the Unicode 17.0 source found all 371 emoji-style bases, with no extras.

With `LC_ALL=en_US.UTF-8` and tmux 3.5a, an in-tree `make check` on
`c997825` completed with 32 passes and two expected failures. This included
the emoji end-to-end capture, the split-frame wrap regression, and the
network-no-diff test. Test stderr contained no round-trip mismatch warnings.

`emoji-variation-benchmark.cc` is a manual microbenchmark, not a network
benchmark. It feeds one million frames through the parser and emulator, calls
`Display::new_frame` for each changed frame, then calls it again with an
unchanged framebuffer. It reports elapsed wall time and emitted display bytes.
Build it against each already-built revision, using that revision's headers and
libraries; for an in-tree build, run from its root:

```sh
c++ -std=gnu++17 -O2 -I. /path/to/emoji-variation-benchmark.cc \
  src/terminal/libmoshterminal.a src/util/libmoshutil.a -ltinfo -o /tmp/opencode/mosh-bench
LC_ALL=en_US.UTF-8 /tmp/opencode/mosh-bench ordinary
LC_ALL=en_US.UTF-8 /tmp/opencode/mosh-bench emoji
```

On one machine, baseline `decd9b7` and updated `c997825`, both built with
`-O2`, respectively took 4.235 and 4.227 seconds for ordinary text, and 2.014
and 1.971 seconds for emoji-heavy text. Ordinary changed-frame output was
47,497,326 bytes for both. Emoji changed-frame output was 15,510,152 and
16,258,724 bytes respectively; the width change alters the rendered screen and
the frames are not equivalent. Unchanged frames emitted zero bytes for both
workloads and revisions. These are single runs, not statistically rigorous
performance results. They do not measure network traffic, end-to-end latency,
or redraws in Kitty.

The reported Kitty/tmux interactive workflow was not tested: Kitty was not
available in this environment. The supplied build script was not run because
its existing build directory would be recursively deleted. The validation build
used a separate worktree instead; matching updated client and server binaries
are needed for deployment.

## e2e-test framework

There are four essential parts to the framework:

* your test script
* `e2e-test`
* `e2e-test-server`
* `e2e-test-subrs`

The test script has two roles: when invoked without arguments, it is a
wrapper script for the overall test, and when invoked with an
argument, it performs a testing-related action.  In wrapper mode, it
invokes e2e-test with action arguments, which are used to invoke the
test script for actions at appropriate points by e2e-test.  These
provide a suite of behaviors that you can use to test various mosh
behaviors.

`e2e-test` is the heart of the framework.  It runs actions as
requested, logs their output, compares and/or validates their results,
and generates the final result (exitstatus, mostly) for the Automake
testing framework used by the mosh build.  For test execution, it runs
an action in an interactive session, in a tmux `screen`, to exercise
some behavior.  The action can optionally be run in a mosh session, or
directly in tmux (doing both and comparing the result is a useful way
to test complex terminal emulation behaviors).  The action generally
writes some output to the terminal that can later be verified by
another action.  Optionally, a client action can generate tty input or
otherwise exercise mosh in some fashion (this capability is untested,
but it's a useful place to use `expect` or other interactive
simulations).  The action is run by `e2e-test-server`, which is a
relatively small wrapper script to capture errors, and capture the
tmux screen.

There are several different categories of actions:

### Execution

`baseline` is an action that almost all tests will use.  This invokes
the test script inside mosh, where it can generate some output, and
then captures the client-side tmux display with `tmux capture-pane`.

`direct` is the same as the above, except that mosh is not used--
`e2e-wrapper-script` and the test script are invoked directly inside
tmux.

`variant` can be used to provide a slightly different action from
`baseline`.

### Verification

`verify` compares captures from the `baseline` and `direct` test
actions, which are expected to be identical.

`same` compares captures from the `baseline` and `variant` test
actions, which are expected to be identical.

`different` compares captures from the `baseline` and `variant` test
actions, which are expected to be different.

`post` is a catchall script hook which allows custom verification
acions to be coded.

### Client wrappers

`tmux` injects a wrapper command into the test command before tmux.
If this is not run, a default command called `hold-stdin` is run
instead.  These commands are expected to hold tmux's stdin open,
possibly injecting tmux commands, while the test runs.  See
`window-resize.test` for an example of this that manipulates tmux
state.  Alternately, this could use expect or something similar.

`client` simply injects a wrapper command into the (long) test command
between tmux and mosh.  It's expected to interact with its wrapped
command line as `expect` might do.  This is not actually tested yet.

### Flags

`mosh-args`, `client-args` and `server-args` inject extra arguments
into the invocations of the respective commands.

## Logging and error reporting

Each execution action is run, and recorded in
`<testname>.test.d/<action>.*`. `<action>.exitstatus` is the
exitstatus from the server wrapper.  `<action>.tmux.log` is the output
of tmux for the entire test run for that action; `<action>.capture` is
a capture of the Mosh client screen after the test action is complete,
generated with `tmux capture-pane`.

In accordance with GNU Automake's test framework, the test should
return these exit status values:

* 0 test success
* 1 test failure
* 77 test skipped (tmux or ssh is unavailable if needed)
* 99 hard error

These values are also used internally between the various scripts;
errors are conveyed out to the build test framework.


## Sample tests

A few tests have been implemented so far to test the framework itself,
and to provide examples for further development.

`e2e-success` is a simple test that executes `baseline` and `direct`
with the same stimulus (simply clearing the screen), and expects to
see identical results.

`e2e-failure` is similar to `e2e-success`, but expects to see
different results from `baseline` and `variant`.  Since it uses the
same stimulus for the two execution action, it fails.  A more
realistic test might be to have `variant` execute some escape sequence
that is absent from `baseline`; this would verify that the escape
sequence actually does something.

`emulation-back-tab` tests an escape sequence that mosh does not
support.  It expects the test to produce the output that would be
generated if the escape sequence were implemented.  If it gets output
as expected when the escape sequence is *not* implemented, the test
fails.  But if the output does not match one of these two cases, the
test returns an error.  This is an example of error handling within
the test framework.

`unicode-later-combining` demonstrates mosh's handling of a Unicode
edge case, a combining character drawn without a printing character in
the same cell.  It verifies the output in the `post` action; since
there are a couple of different Unicode renderings that are reasonable
in this case, a regex that covers both is used.  It also implements an
unused `variant` action that draws blank-space+combiner in a correct
fashion.

## Notes

The shell command `printf` is generally used in place of
`echo` in this framework, because of its more precisely-specified and
portable behavior.  But beware, even `printf` varies between systems--
GNU printf, for example, implements `\e`, which is a non-POSIX
extension unavailable in BSD implementations

It's fairly simple to test each of these scripts independently, but
the entire chain is a bit prone to behaving oddly in hard-to-debug
ways.  `set -x` is your friend here.

The test scripts are a bit fragile about timeouts.  They will
generally run correctly on an unloaded machine without the `make -j`
flag.  Using `make -j` is obviously very convenient for development,
and it works fine on faster machines, but I don't recommend it for
automated testing.
