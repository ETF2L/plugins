#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of etf2l-sourcetv: only what needs the real game, the
# engine's SourceTV and demoadddata; everything else is tested with sm-runner
# in tests/. It runs against a server with etf2l-sourcetv, its dependencies
# and the test plugin of tests/e2e/etf2l-sourcetv-tests/: the local test
# server of server/compose.yaml, or tf2-mini-server in CI. It restarts the
# server's container for a clean state, drives it over RCON, with bots for
# matches, runs the fake demos.tf the plugin uploads to and reads the outcome
# from the server's console, the files in the container and the uploads. See
# the POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use File::Temp qw(tempdir);
use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;
use Time::HiRes qw(sleep time);

use Games::TF2::Demo;

use Etf2lSourceTV::Test::FakeDemosTf;
use Etf2lSourceTV::Test::Server;

Readonly my $DEMOSTF_PORT          => 27223;
Readonly my $COUNTDOWN_SECONDS     => 3;
Readonly my $MATCH_START_SECONDS   => 30;
Readonly my $GAME_OVER_SECONDS     => 90;
Readonly my $STOP_SECONDS          => 15;
Readonly my $UPLOAD_SECONDS        => 30;
Readonly my $MAP_SECONDS           => 60;
Readonly my $SETTLE_SECONDS        => 2;
Readonly my $REWRITE_SECONDS       => 3;
Readonly my $MAP_SETTLE_SECONDS    => 3;
Readonly my $DELETE_SECONDS        => 20;
Readonly my $HOLD_BACK_SECONDS     => 5;
Readonly my $FOREIGN_SECONDS       => 5;
Readonly my $RESET_SECONDS         => 15;
Readonly my $RELOAD_SECONDS        => 30;
Readonly my $SOURCETV_BACK_SECONDS => 40;
Readonly my $BOT_SECONDS           => 20;
Readonly my $BOT_POLL_SECONDS      => 2;
Readonly my $SOURCETV_ACTIVE       => qr/SourceTV broadcast active/;

my $server  = Etf2lSourceTV::Test::Server->new;
my $game    = $server->game;
my $demosTf = Etf2lSourceTV::Test::FakeDemosTf->new(port => $DEMOSTF_PORT, uploads => tempdir(CLEANUP => 1));
defer { $demosTf->stop }

note('restarting the test server');
$server->restart;
$server->markConsole;
clearFiles();
configure();

subtest 'a foreign recording' => \&checkForeign;
subtest 'a match'             => \&checkMatch;
$server->reconnect;
subtest 'a reset by a map change' => \&checkResetByMapChange;
$server->reconnect;
subtest 'the SourceTV slot' => \&checkSourceTVSlot;

done_testing;

# Needs the engine: the plugin hooks the engine's own tv_record and
# tv_stoprecord with RegServerCmd and notices a foreign recording by the demo
# file SourceTV writes; in sm-runner both commands are the test's stand-ins,
# which only assume how the engine behaves.
sub checkForeign () {

	# The engine's tv_record creates no directories, and clearFiles removed
	# tf/e2e/ (the plugin creates it only for its own recordings).
	$server->inContainer('mkdir', '-p', "$game/e2e");
	defer { $server->inContainer('rm', '-f', "$game/e2e/foreign.dem") }
	$server->markConsole;
	$server->run('tv_record e2e/foreign');
	sleep($SETTLE_SECONDS);
	my $status = $server->run('sm_record status');
	like($status, qr{foreign recording: e2e/foreign\.dem}, 'a foreign tv_record is noticed');
	$server->run('tv_stoprecord');
	ok(scalar $server->waitForConsole(qr{Foreign recording stopped: e2e/foreign\.dem}, $FOREIGN_SECONDS), 'its stop is announced');
	return;
}

# Needs the game: etf2l-tournament-state follows a real match through the
# game's events, SourceTV really records the demo from the first round to game
# over, and demoadddata really rewrites it before the upload; sm-runner has no
# game, no SourceTV and no demoadddata, so its tests fire the forwards and the
# rewrite themselves.
sub checkMatch () {
	addBots();
	$server->run('mp_timelimit 1');
	sleep($SETTLE_SECONDS);
	$server->markConsole;
	my $restarted = time;
	$server->run("mp_restartgame $COUNTDOWN_SECONDS");
	my ($started) = $server->waitForConsole(qr{Recording started: e2e/match-}, $MATCH_START_SECONDS);
	ok(defined $started, 'a match recording starts') or return;

	# Announced a second after tv_record; at the countdown's start it would be
	# seen about a second after mp_restartgame.
	my $countdown = time - $restarted;
	ok($countdown >= $COUNTDOWN_SECONDS, "it starts with the first round, after the $COUNTDOWN_SECONDS second countdown")
	  or diag(sprintf('seen %.1f seconds after mp_restartgame', $countdown));
	my ($demo) = $started =~ m{e2e/(match-\S+\.dem)};

	ok(scalar $server->waitForConsole(qr/Game_Over" reason "Reached Time Limit"/, $GAME_OVER_SECONDS), 'the match reaches game over') or return;
	my ($stopped) = $server->waitForConsole(qr{Recording stopped: e2e/\Q$demo\E \(\d+ rounds, [\d.]+ MB\)}, $STOP_SECONDS);
	ok(defined $stopped,                                                                  'the recording stops after game over');
	ok(scalar $server->waitForConsole(qr{Uploaded e2e/\Q$demo\E: http}, $UPLOAD_SECONDS), 'the match is uploaded');
	my $stored = $demosTf->storedUpload($demo);
	is(defined $stored ? hltvChaseTicks($stored) : undef, [0], 'the upload is the rewritten demo, with the event the test plugin put in');
	return;
}

# Needs the game and demoadddata: etf2l-tournament-state resets the real match
# at the map change, and the deletion of its demo has to wait for
# demoadddata's real rewrite of the demo the engine stopped, which would bring
# a demo deleted too early back; sm-runner's tests fire the reset and the
# rewrite themselves.
sub checkResetByMapChange () {
	changeMap();
	addBots();
	sleep($SETTLE_SECONDS);
	$server->markConsole;
	$server->run("mp_restartgame $COUNTDOWN_SECONDS");
	my ($started) = $server->waitForConsole(qr{Recording started: e2e/match-}, $MATCH_START_SECONDS);
	ok(defined $started, 'a second match recording starts') or return;
	my ($demo) = $started =~ m{e2e/(match-\S+\.dem)};

	$server->run('changelevel cp_badlands');
	$server->waitForConsole(qr/Holding back the map change/, $HOLD_BACK_SECONDS);
	$server->run('sm_record mapchange now');
	my ($reset) = $server->waitForConsole(qr{Match reset, discarding e2e/\Q$demo\E}, $RESET_SECONDS);
	ok(defined $reset, 'mapchange now changes the map and the match is reset');

	# Deleted by a timer, which runs once the new map is loaded.
	my $path = "$game/e2e/$demo";
	ok(Etf2lSourceTV::Test::Server::waitFor($DELETE_SECONDS, sub { !$server->hasFile($path) }), "the reset match's demo is deleted");
	sleep($REWRITE_SECONDS);
	ok(!$server->hasFile($path) && !$server->hasFile("$path.rewrite.tmp"), 'after its rewrite, which the deletion waited for, it stays deleted');
	return;
}

# With tv_enable 0 the next map starts without the SourceTV bot; the server's
# server.cfg turns tv_enable on again at the map's start, which the plugin
# answers with a reload of the map, so the bot joins. Needs the engine: whether
# the SourceTV bot really joins only after the reload is the engine's doing;
# sm-runner's tests only see the plugin reload the map.
sub checkSourceTVSlot () {
	waitForMap();
	sleep($MAP_SETTLE_SECONDS);
	my $sourceTVName = $server->rcon->cvar('tv_name');
	$server->markConsole;
	$server->run('tv_enable 0');
	$server->run('changelevel cp_badlands');
	ok(scalar $server->waitForConsole(qr/tv_enable turned on without the SourceTV bot, reloading the map/, $RELOAD_SECONDS), 'enabling SourceTV without its bot on an empty server reloads the map');
	ok(Etf2lSourceTV::Test::Server::waitFor($SOURCETV_BACK_SECONDS, sub { sourceTVActiveAfterReload() }),                    'SourceTV is back after the reload');
	$server->reconnect;
	ok(Etf2lSourceTV::Test::Server::waitFor($BOT_SECONDS, sub { hasSourceTVBot($sourceTVName) }, $BOT_POLL_SECONDS), 'the SourceTV bot is on the server')
	  or diag("no bot named $sourceTVName");
	return;
}

# Whether the console shows SourceTV broadcasting after the reload's line.
sub sourceTVActiveAfterReload () {
	my @lines = $server->consoleLines;
	my ($reloadAt) = grep { $lines[$_] =~ /reloading the map/ } 0 .. $#lines;
	return 0 unless defined $reloadAt;
	return scalar grep { /$SOURCETV_ACTIVE/ } @lines[ $reloadAt .. $#lines ];
}

sub hasSourceTVBot ($name) {
	return scalar grep { $_->bot && $_->name eq $name } $server->rcon->status->players;
}

# The demo ticks of the hltv_chase events of a demo.
sub hltvChaseTicks ($path) {
	my $events = Games::TF2::Demo->new(file => $path, entities => 0, temp_entities => 0, sounds => 0)->items(kinds => ['GameEvent']);
	my @ticks;
	while (defined(my $event = $events->next)) {
		push @ticks, $event->demo_tick if $event->name eq 'hltv_chase';
	}
	return \@ticks;
}

sub clearFiles () {
	$server->inContainer('rm', '-rf', "$game/e2e", "$game/addons/sourcemod/data/etf2l-sourcetv-uploads.txt");
	return;
}

# The test's cvars; set again after every map change, since SourceMod runs
# cfg/sourcemod/etf2l-sourcetv.cfg on it.
sub configure () {
	$server->run('sm_etf2l_sourcetv_path e2e');
	$server->run('sm_etf2l_sourcetv_demostf_apikey test');
	return;
}

sub addBots () {
	$server->run('tf_bot_add 2 red; tf_bot_add 2 blue');
	return;
}

# Waits until a map change is done and SourceTV is back, and sets the test's
# cvars again.
sub waitForMap () {
	$server->waitForConsole($SOURCETV_ACTIVE, $MAP_SECONDS);
	sleep($SETTLE_SECONDS);
	configure();
	return;
}

# A new map for the next match; a changelevel right after a match waits the
# rest of tv_delay.
sub changeMap () {
	$server->markConsole;
	$server->run('changelevel cp_badlands');
	waitForMap();
	return;
}

__END__

=head1 NAME

t/e2e.t - End-to-end test of etf2l-sourcetv

=head1 SYNOPSIS

	docker compose -f server/compose.yaml up -d --build
	prove -v t/e2e.t

=head1 DESCRIPTION

Tests only what needs the real game, the engine's SourceTV and demoadddata;
everything else is tested with sm-runner in F<tests/>. The server needs
etf2l-sourcetv, etf2l-tournament-state, etf2l, the extensions demoadddata,
getopt, smarchive and SteamWorks, the test plugin of
F<tests/e2e/etf2l-sourcetv-tests/>, which puts an C<hltv_chase> event at
tick 0 into every demo SourceTV records so that demoadddata rewrites every
stopped demo, and its cfg files (F<cfg/cp_badlands.cfg>: tournament mode, no
bots; F<cfg/sourcemod/etf2l-sourcetv.cfg>: uploads to 127.0.0.1:27223).

The test restarts the server's container for a clean state (waiting until
SourceTV broadcasts and RCON answers), deletes F<tf/e2e/> and the plugin's
upload state, sets C<sm_etf2l_sourcetv_path e2e> and runs a fake demos.tf
on 127.0.0.1:27223 (L<Etf2lSourceTV::Test::FakeDemosTf>), which stores the
uploads in a scratch directory. It reads the outcome from the server's
console (C<docker logs>), the files in the container and the uploads. A run
takes about three minutes: one match runs into its one minute time limit.

=over

=item a foreign recording

A C<tv_record e2e/foreign> of someone else is noticed (C<sm_record status>
names it), and its end by C<tv_stoprecord> is announced.

=item a match

With four bots and C<mp_timelimit 1>, C<mp_restartgame 3> starts a match
recording, after the 3 second countdown; the match reaches game over by the
time limit, the recording stops with its rounds and size, the match is
uploaded, and the upload is the demo demoadddata rewrote: its only
C<hltv_chase> event is the test plugin's at demo tick 0.

=item a reset by a map change

On a new map, a second match recording starts; a C<changelevel> is held
back, C<sm_record mapchange now> changes the map and the match is reset,
its demo is deleted within 20 seconds and, after the rewrite the deletion
waited for, stays deleted (no demo and no C<.rewrite.tmp>).

=item the SourceTV slot

A map started with C<tv_enable 0> on an empty server, which the server's
F<server.cfg> turns on again, is reloaded by the plugin; SourceTV broadcasts
again after the reload, and the SourceTV bot, the bot named like
C<tv_name>, is on the server.

=back

=head1 ENVIRONMENT

Without these the test uses the local test server of F<server/compose.yaml>.

=over

=item ETF2L_SOURCETV_E2E_HOST, ETF2L_SOURCETV_E2E_PORT, ETF2L_SOURCETV_E2E_PASSWORD

RCON: default 127.0.0.1, 27140 and tf2dev.

=item ETF2L_SOURCETV_E2E_CONTAINER

The server's docker container, which the test restarts, whose logs are the
console and whose files it reads; default C<tf2-etf2l-sourcetv-test>.

=back

=cut
