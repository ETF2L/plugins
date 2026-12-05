#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of the etf2l-pause plugin against a running server with
# the plugin and the test plugin of tests/e2e/pause-probe/: the local test
# server of server/compose.yaml, or tf2-mini-server in CI. It drives the
# server over RCON while headless players pause, chat, unpause and join, and
# reads the game's state with the test plugin's pause_probe. See the POD at
# the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use List::Util qw(all any uniqnum);
use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;
use Time::HiRes qw(time);

use Etf2lPause::Test::Server;

Readonly my $COUNTDOWN_SECONDS => 5;
Readonly my @CHAT_LINES        => qw(first second third fourth fifth);
Readonly my @CHANGED_CVARS     => qw(sm_etf2l_pause_countdown sm_etf2l_pause_auto sm_etf2l_pause_auto_cooldown mp_tournament);
Readonly my $ATTACK2           => 2048;
Readonly my $JOIN_SECONDS      => 30;
Readonly my $PAUSE_SECONDS     => 15;
Readonly my $SAMPLE_SECONDS    => 0.5;

# Longer than the engine's TALK_INTERVAL of 0.66 seconds, within which it
# drops a client's next say.
Readonly my $SAY_SECONDS     => 1;
Readonly my $MAX_SAMPLES     => 40;
Readonly my $FAST_STEP       => 0.1;
Readonly my $RCON_STEP       => 0.2;
Readonly my $MATCH_SECONDS   => 4;
Readonly my $TIMEOUT_SECONDS => 4;
Readonly my $UNPAUSING       => 'is unpausing the game';

my $server = Etf2lPause::Test::Server->new;
ok($server->run('sm plugins list') =~ /ETF2L Pause/, 'the plugin is loaded') or bail_out('the plugin is not loaded');

my %saved = map { $_ => $server->rcon->cvar($_) } @CHANGED_CVARS;
{
	defer {
		$server->unpauseNow;
		$server->leaveAll;
		$server->rcon->set_cvars(%saved);
	}
	runChecks();
}

done_testing;

sub runChecks () {

	# A spectator stays for every check: the first player to join an empty
	# server makes the game wait for players, whose end restarts the round (a
	# cloaked spy respawns uncloaked) and is no live match.
	my $host    = $server->connect('e2e-host');
	my $joined  = $server->waitUntil(20, sub { $host->inGame });
	my $stopped = $joined && $server->waitUntil(90, sub { !$server->probe->{waiting} }, 1);
	ok($stopped, 'a spectator joins and the game stops waiting for players') or return;

	foreach my $scenario ([ 'pause' => \&checkPause ], [ 'ubercharge' => \&checkUbercharge ], [ 'join' => \&checkJoin ]) {
		$server->unpauseNow;
		subtest $scenario->@*;
	}
	$server->unpauseNow;
	runMatchScenarios();
	return;
}

# A spy that cloaks, pauses, chats five times, and unpauses.
sub checkPause () {
	my $name     = 'pause-spy';
	my $spy      = $server->connect($name);
	my $deadline = time + $JOIN_SECONDS;
	defer { $server->leave($spy); }
	$server->waitUntil($JOIN_SECONDS, sub { $spy->inGame });
	$server->pass(1);
	$spy->command('jointeam red')->command('joinclass spy');
	$server->pass(7);
	$spy->controls(buttons => $ATTACK2);
	$server->pass(0.3);
	$spy->controls;
	$server->pass(2);
	$spy->command('pause');

	# Real game: the plugin pauses through engine functions found by the
	# signatures of its gamedata, which the sm-runner tests replace.
	ok($server->waitUntil($deadline - time, sub { $server->isPaused }, $RCON_STEP), "a player's pause command pauses the game") or return;

	my @during;
	my $sample = sub ($seconds) {
		my $end = time + $seconds;
		while (time < $end && @during < $MAX_SAMPLES) {
			push @during, $server->probe->{cloak}{$name};
			$server->pass($SAMPLE_SECONDS);
		}
	};
	$sample->(1.5);
	foreach my $line (@CHAT_LINES) {
		$spy->command("say $line");
		$sample->($SAY_SECONDS);
	}
	$sample->(2);
	$spy->command('pause');
	until ($spy->said($UNPAUSING) || @during >= $MAX_SAMPLES) {
		push @during, $server->probe->{cloak}{$name};
		$server->pass($SAMPLE_SECONDS);
	}
	my @meters = grep { defined } @during;

	# Real game: the sm-runner tests only show which detoured calls the
	# plugin skips; whether that stops the cloak meter is the game's doing.
	ok(@meters >= 5 && $meters[0] > 0 && $meters[0] < 100 && (uniqnum @meters) == 1, "the spy's cloak meter stands still during the pause")
	  or diag("@meters[0 .. ($#meters < 11 ? $#meters : 11)]");

	# Real game: whether the engine's chat path asks the detoured
	# CanPlayerTalk and delivers the messages while it is paused.
	my @chat    = $spy->chat;
	my @arrived = grep {
		my $line = $_;
		any { $_ eq $line } @chat
	} @CHAT_LINES;
	is(\@arrived, [@CHAT_LINES], 'five chat messages in a row arrive during the pause');

	my $started = time;

	# Real game: the second pause command must not reach the engine's own
	# pause command, which would unpause at once; the sm-runner tests have
	# only stand-ins for the engine's commands.
	ok($server->isPaused, 'the game stays paused during the countdown');
	my $unpaused = $server->waitUntil($COUNTDOWN_SECONDS + 5, sub { !$server->isPaused }, $FAST_STEP);
	my $took     = time - $started;

	# Real game: SourceMod's timers advance by a tick per server frame while
	# the engine is paused, so whether the countdown runs in real time and
	# its end really unpauses depends on the paused engine; sm-runner's time
	# is simulated.
	ok($unpaused && $took > $COUNTDOWN_SECONDS - 1.5 && $took < $COUNTDOWN_SECONDS + 1, 'the game is unpaused after about 5 seconds') or diag(sprintf('%.1f s', $took));

	$server->pass(2);
	my $after = $server->probe->{cloak}{$name};

	# Real game: the game simulates the spy again after the real unpause.
	ok(@meters && defined $after && $after < $meters[0], 'the cloak meter drains again after the pause') or diag(($meters[0] // 'undef') . ' -> ' . ($after // 'undef'));
	return;
}

# The console pauses while a medic of the bot match heals someone.
sub checkUbercharge () {
	my $rising = $server->waitUntil(60, \&risingCharges, 0);
	ok($rising, 'a medic builds ubercharge before the pause') or return diag(chargesText($server->probe->{charge}));
	$server->run('pause');
	my $paused = $server->waitUntil(5, sub { $server->isPaused }, $RCON_STEP);
	my $first  = $server->probe->{charge};
	$server->pass(3);
	my $second = $server->probe->{charge};
	my @medics = grep { exists $first->{$_} && exists $second->{$_} } keys $rising->%*;

	# Real game: as with the cloak meter, only the game shows whether the
	# skipped calls stop the ubercharge of a medic the paused frame simulates.
	ok($paused && @medics && (all { $first->{$_} == $second->{$_} } @medics), "a medic's ubercharge stands still during the pause")
	  or diag(join ', ', map { "$_: " . ($first->{$_} // 'undef') . ' -> ' . ($second->{$_} // 'undef') } sort keys $rising->%*);
	$server->unpauseNow;
	return;
}

# A player that joins while another one keeps the game paused.
sub checkJoin () {
	my $pauser   = $server->connect('pause-holder');
	my $deadline = time + $PAUSE_SECONDS;
	defer { $server->leave($pauser); }
	$server->waitUntil($PAUSE_SECONDS, sub { $pauser->inGame });
	$server->pass(1);
	$pauser->command('pause');
	my $paused = $server->waitUntil($deadline - time, sub { $server->isPaused }, $RCON_STEP);
	ok($paused, 'the game is paused for the joining player') or return;
	my $joiner = $server->connect('pause-joiner');
	defer { $server->leave($joiner); }

	# Real game: whether a real client gets in on the one snapshot the
	# plugin makes the paused engine send, and whether the client already
	# there survives those frames, only the engine and real clients show.
	my $joined = $server->waitUntil(12, sub { $joiner->inGame });
	ok($joined && $server->isPaused, 'a player joins while the game is paused');
	ok($pauser->connected,           'the player who was there stays connected');
	return;
}

# The scenarios of a live match: tournament mode, live at once, since
# mp_restartgame skips the teams' ready.
sub runMatchScenarios () {
	$server->run('mp_tournament 1');
	$server->run('mp_restartgame 1');
	$server->pass($MATCH_SECONDS);
	defer {
		# Back to the bot match, which takes a restart: a server left in
		# tournament mode's state refuses the next run's players their team.
		$server->run('mp_tournament 0');
		$server->run('mp_restartgame 1');
		setAutoPause(0);
		$server->pass($MATCH_SECONDS);
	}
	foreach my $scenario ([ 'auto pause after a disconnect' => sub { checkAuto(0) } ], [ 'auto pause after a timeout' => sub { checkAuto(1) } ]) {
		$server->unpauseNow;
		subtest $scenario->@*;
	}
	$server->unpauseNow;
	return;
}

# A player of red leaves, cleanly or without a word, while one of blue
# watches.
sub checkAuto ($timesOut) {
	my $how = $timesOut ? 'is timing out' : 'disconnected';
	setAutoPause(1);
	my $watcher = $server->connect('auto-blue');
	my $leaver  = $server->connect('auto-red');
	defer {
		$server->leave($watcher);
		$server->leave($leaver);
	}
	my $inGame = $server->waitUntil($JOIN_SECONDS, sub { $watcher->inGame && $leaver->inGame });
	if ($inGame) {
		$server->pass(1);
		$watcher->command('jointeam blue')->command('joinclass soldier');
		$leaver->command('jointeam red')->command('joinclass soldier');
	}
	$server->pass(3);
	ok($inGame && !$server->isPaused, "both players are in their teams before one $how") or return;

	if   ($timesOut) { $server->abandon($leaver); }
	else             { $server->leave($leaver); }
	my $left   = time;
	my $paused = $server->waitUntil(20, sub { $server->isPaused }, $FAST_STEP);
	my $took   = time - $left;

	# Real game: the sm-runner tests fake both the disconnect and
	# IsClientTimingOut. Whether the engine reports a client that vanished
	# without a word as timing out, after 4 seconds without a packet, and
	# whether the pause the plugin takes in the frame after the engine's own
	# disconnect really holds, only a real server shows; it also tells the
	# live match from the real game rules after mp_restartgame.
	my $earliest = ($timesOut ? $TIMEOUT_SECONDS : 0) - 1;
	ok($paused && $took > $earliest && $took < $earliest + 4, "the game is paused automatically at once after a player $how") or diag(sprintf('%.1f s', $took));

	# Off before the watcher leaves, whom blue would be missing.
	setAutoPause(0);
	$server->pass(1);
	$server->leave($watcher);
	return unless $timesOut;

	# The server would keep the vanished player on red until it drops it,
	# long enough to refuse the next run's spy red as unbalanced.
	$server->run('kick ' . $leaver->name);
	$leaver->close;
	return;
}

# The medics whose ubercharge builds, not full yet, by name; undef for none.
sub risingCharges () {
	my $before = $server->probe->{charge};
	$server->pass(2);
	my $after  = $server->probe->{charge};
	my %rising = map { $_ => $after->{$_} } grep { exists $before->{$_} && $before->{$_} < $after->{$_} && $after->{$_} < 1.0 } keys $after->%*;
	return %rising ? \%rising : undef;
}

sub chargesText ($charges) {
	return join ', ', map { "$_: $charges->{$_}" } sort keys $charges->%*;
}

# Switches the automatic pause on, without the cooldown that would keep the
# second check's pause for the same team from coming, or off, so that
# players leaving between the checks pause nothing.
sub setAutoPause ($enabled) {
	$server->run("sm_etf2l_pause_auto $enabled");
	$server->run('sm_etf2l_pause_auto_cooldown 0');
	return;
}

__END__

=head1 NAME

t/e2e.t - End-to-end test of etf2l-pause

=head1 SYNOPSIS

	docker compose -f server/compose.yaml up -d --build
	prove -v t/e2e.t

=head1 DESCRIPTION

Runs against a server on C<sv_lan 1> and C<sv_pausable 1> with the plugin and
the test plugin of F<tests/e2e/pause-probe/>, whose C<pause_probe> prints
whether the game is paused, whether it waits for players, every spy's cloak
meter and every medic's ubercharge. Headless players
(L<Games::TF2::Server::Player>) pause, chat, unpause and join. A run takes
about one and a half minutes.

Only what the real game shows is checked here; the plugin's own logic
(countdown, cancel, match rules, budgets, referees, cvars, ...) is tested by
the sm-runner tests in F<tests/>. The test restores
C<sm_etf2l_pause_countdown>, C<sm_etf2l_pause_auto>,
C<sm_etf2l_pause_auto_cooldown> and C<mp_tournament> at the end.

=over

=item * the plugin is loaded (bails out otherwise);

=item * a spectator joins, and the game stops waiting for players (the
other checks run only then; the spectator stays for all of them);

=item * pause: a player's pause command pauses the game; a cloaked spy's
cloak meter stands still during the pause; five chat messages in a row
during the pause, a second apart, all arrive (the engine drops a client's
say within 0.66 seconds of its last one, its TALK_INTERVAL); a second
pause command starts the countdown, the game stays paused meanwhile and is
unpaused after about 5 seconds; the cloak meter drains again after it;

=item * ubercharge: a medic of the bot match builds ubercharge before the
console's pause, and it stands still during the pause;

=item * join: a player's pause holds the game; a player joins while the game
is paused, and the player who was there stays connected;

=item * auto pause after a disconnect, auto pause after a timeout: in a live
match (tournament mode, started with C<mp_restartgame>) with the automatic
pause on and without its cooldown, both players are in their teams; the game
is paused automatically at once for a team whose player disconnected
(within 3 seconds), and for one whose player falls silent for good and is
timing out (between 3 and 7 seconds).

=back

=head1 ENVIRONMENT

Without these the test uses the local test server of F<server/compose.yaml>.

=over

=item ETF2L_PAUSE_E2E_HOST, ETF2L_PAUSE_E2E_PORT, ETF2L_PAUSE_E2E_PASSWORD

RCON: default 127.0.0.1, 27015 and tf2dev. Players join the same port.

=item ETF2L_PAUSE_E2E_ADDRESS

The address players reach the server on, not 127.0.0.1, which it ignores;
default the IPv4 address of eth0.

=item ETF2L_PAUSE_E2E_TABLES

A demo the server recorded, for its send tables; without it the test records
one with C<tv_record> and copies it out of the server's container.

=item ETF2L_PAUSE_E2E_CONTAINER

The server's container, for that copy; default C<tf2-etf2l-pause-test>.

=back

=cut
