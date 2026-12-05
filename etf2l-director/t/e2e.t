#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of the director's cut in the demo, against a running
# server with tf2director, demoadddata, stvcameras, the etf2l plugin, the
# director and its config of tests/e2e/cfg/, and twelve bots playing: the
# local test server of server/compose.yaml, or tf2-mini-server in CI. It
# drives the server over RCON, records a demo with SourceTV while the director
# cuts and a SourceTV spectator (Games::TF2::Server::SourceTV) watches, and
# reads the rewritten demo with Games::TF2::Demo. See the POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use Games::TF2::Demo::Vector;
use List::Util qw(any max);
use Readonly;
use Scalar::Util qw(refaddr);
use Syntax::Keyword::Defer;
use Test2::V0;

# After Test2::V0, whose warnings would bring back those of try.
use Feature::Compat::Try;
use Time::HiRes qw(sleep time);

use Etf2lDirector::Test::Cut;
use Etf2lDirector::Test::Demo;
use Etf2lDirector::Test::Server;
use Etf2lDirector::Test::Spectator;
use Etf2lDirector::Test::Timeline;

Readonly my $DEMO_NAME => 'e2e-director';

# How long the demo is recorded, and when the round is restarted, in seconds
# into the recording: its rollout (about 16 seconds with the pre-round time)
# ends well before the stop.
Readonly my $RECORD_SECONDS        => 60;
Readonly my $RESTART_AFTER_SECONDS => 15;
Readonly my $SETTLE_SECONDS        => 2;

# The spectator watches from before the recording until this long after its
# stop plus tv_delay.
Readonly my $SPECTATOR_EXTRA_SECONDS => 20;

Readonly my $STATUS_SECONDS => 30;
Readonly my $DEMO_SECONDS   => 30;
Readonly my $RETRY_SECONDS  => 1;

# tf2director's PLANNED_RIG_FIRST (RIG_COUNT, MAXPLAYERS + 2): the planned rigs
# are numbered from it. They have twelve entity pairs.
Readonly my $PLANNED_RIG_FIRST => 103;
Readonly my $PLANNED_PAIRS     => 12;
Readonly my $VIEW_HEIGHT       => 72.0;

# The log's planned poses have one decimal; origins are networked with 1/32
# unit precision.
Readonly my $LOG_TOLERANCE   => 0.6;
Readonly my $FRAME_TOLERANCE => 0.5;

Readonly my $RESPAWNED   => 'Camera rigs: causal (rigs respawned)';
Readonly my $TAIL_LINE   => "Decided the recording's last";
Readonly my $TAIL_END_RE => qr/Decided the recording's last [\d.]+s: \d+ broadcasts until broadcast tick (\d+)/;
Readonly my $SHOWN       => 5;

my $server = Etf2lDirector::Test::Server->new;
my $rcon   = $server->rcon;

# Kept: the real extensions load only into the real game server; smrunner
# cannot load them and the sm-runner tests compile the plugin without them.
subtest 'the director and its extensions run' => sub {
	my $extensions = $server->run('sm exts list');
	ok($extensions                     =~ /TF2 Director/,     'tf2director runs');
	ok($extensions                     =~ /Demo Add Data/,    'demoadddata runs');
	ok($extensions                     =~ /SourceTV Cameras/, 'stvcameras runs');
	ok($server->run('sm plugins list') =~ /ETF2L Director/,   'the director runs');
};

my $delay  = $rcon->cvar('tv_delay');
my $status = plannedStatus();
bail_out('the director does not run the planned rigs: ' . ($status =~ /(Camera rigs: [^\n]*)/ ? $1 : $status)) unless $status =~ /Camera rigs: planned/;
my %entities = plannedEntities($status);
bail_out('the planned rigs do not have their entity pairs: ' . scalar(keys %entities) . ' pairs') unless keys %entities == $PLANNED_PAIRS;

my $errorsBefore = $server->directorErrors;
my @tracked      = sort { $a <=> $b } map { $_->@* } values %entities;
my $recording    = record($server->tables, @tracked);

# Kept: demoadddata's rewrite of the real demo after the stop and its parse;
# smrunner has no SourceTV, no demo file and no rewrite.
my ($demo, @events) = directorEventsWithin($DEMO_SECONDS);
ok(scalar @events, 'the rewritten demo parses and has director events') or bail_out('the rewritten demo has no director events');

my $timeline = Etf2lDirector::Test::Timeline->new(file => $server->fetch("demos/$DEMO_NAME.timeline.jsonl"));
my @shots    = $timeline->shots;
my $cut      = Etf2lDirector::Test::Cut->new(shots => \@shots, events => \@events, recordingTick => $timeline->recording->{tick});

subtest 'the cut in the demo' => \&checkCut;
subtest 'the round restart'   => \&checkRoundRestart;
subtest 'the planned rigs'    => \&checkPlannedRigs;
subtest 'the tail'            => \&checkTail;

# Kept: errors of the real gamedata, extensions and game data show only on the
# real server.
my $errors = $server->directorErrors - $errorsBefore;
verify($errors == 0, 'the director logged no errors', "$errors lines in SourceMod's error log");

# The real game thread's cost of the director steps, printed only.
note($server->run('sm_etf2l_director status') =~ /(Director steps this map: [^\n]*)/ ? $1 : 'no step times in the status');

done_testing;

# Kept: the real recording's tick offset, the extension's timeline log and the
# rewritten demo agree only in the real game; sm-runner tests the plugin's
# demo ticks against a fake demoadddata.
sub checkCut () {
	my @missing = $cut->missing;
	verify(
		!@missing && $cut->found > 0,
		'every shot of the log is in the demo at the tick it frames',
		$cut->found . ' of ' . scalar($cut->cut) . ' at offset ' . $cut->offset . ', missing [' . join(', ', map { "$_->[0] $_->[1]{kind} $_->[1]{target}" } shown(@missing)) . ']'
	);

	my @strays = $cut->strays;
	verify(!@strays, 'the demo has no director events beyond the shots', '[' . join(', ', shown(@strays)) . ']');

	# Kept: the opening shot really lands at demo tick 0 of the rewritten demo;
	# sm-runner tests that the plugin hands it to demoadddata for tick 0.
	ok((any { $_->{tick} == 0 } @events), "a shot is on air at the recording's start, at demo tick 0");
	return;
}

sub checkRoundRestart () {

	# Kept: only the real game's mp_restartround removes entities, and the
	# detour of its round cleanup that keeps the rigs' needs the game binary.
	my $respawns = count($server->etf2lLog, $RESPAWNED) - $recording->{respawnsBefore};
	verify($respawns == 0, "the round restart kept the rigs' entities", "$respawns switches to respawned rigs");

	# Kept: the real restart's events and the bots' positions through the real
	# tf2director give the rollout; sm-runner fakes the extension.
	my @roundStarts = map { $_->{tick} } grep { $_->{kind} eq 'round_start' } $timeline->facts;
	my $restart     = $roundStarts[-1];
	my %teams       = map { $_->{target} => 1 } grep { defined $restart && $_->{reason} eq 'rollout' && $_->{broadcast_tick} >= $restart } @shots;
	my $teams       = join(',', sort { $a <=> $b } keys %teams);
	verify($teams eq '2,3', "the restarted round's rollout shows both teams", 'round start at ' . ($restart // 'none') . ", rollout teams [$teams]");
	return;
}

# Kept: the planned rigs' poses go into the demo through demoadddata and to
# spectators through stvcameras's rewrites of SourceTV's frames; only the real
# demo and a real SourceTV spectator show them.
sub checkPlannedRigs () {
	my @rigs     = $timeline->rigs;
	my $lastTick = max(0, map { $_->{tick} } @rigs);
	my @windows  = $cut->plannedWindows($PLANNED_RIG_FIRST, $lastTick);
	verify(scalar @windows, 'planned shots went on air', scalar(@windows) . ' planned shots');

	my $poses = $demo->poses(@tracked);
	my ($compared, @wrong) = compareLogPoses(\@windows, \@rigs, $poses);
	verify($compared > 0 && !@wrong, "the demo has the planned rigs at the log's planned poses", "$compared poses compared, " . scalar(@wrong) . ' off, first [' . join('; ', shown(@wrong)) . ']');

	my $seen = $recording->{seen};
	($compared, @wrong) = compareLive(\@windows, $seen, $poses);
	diag(seenSummary($seen, @windows)) unless $compared;
	verify($compared > 0 && !@wrong, 'spectators saw the planned rigs where the demo has them', "$compared frames compared, " . scalar(@wrong) . ' off, first [' . join('; ', shown(@wrong)) . ']');
	return;
}

# Kept: the tail's shots, decided after the stop, in the rewritten demo
# (sm-runner tests the decision, its debug line and the queue).
sub checkTail () {
	my $tailEnd    = $recording->{tailEnd};
	my $delayTicks = sprintf('%.0f', $delay / $timeline->recording->{tick_interval});
	my @tailShots  = grep { defined $tailEnd && $_->{broadcast_tick} > $tailEnd - $delayTicks } @shots;
	my %inTail     = map  { refaddr($_) => 1 } @tailShots;
	my @tailInDemo = grep { $inTail{refaddr($_->[1])} } $cut->cut;
	verify(
		@tailShots && @tailInDemo == @tailShots,
		"the tail's shots are in the log and in the demo",
		defined $tailEnd ? scalar(@tailInDemo) . ' of ' . scalar(@tailShots) : 'no new tail line in the ETF2L log'
	);
	return;
}

# Records the demo while a spectator watches the planned rigs' entities: the
# round is restarted during the recording, the tail line of the ETF2L log is
# read at its stop. The spectator polls in short slices between the RCON
# steps, since only polling moves its connection.
sub record ($tables, @entities) {

	# The signon of a spectator takes seconds at the default rate.
	my %saved = $rcon->set_cvars(tv_maxrate => 0);
	defer { $rcon->set_cvars(%saved) }

	my $spectator = Etf2lDirector::Test::Spectator->new(address => $server->spectatorAddress, tables => $tables, entities => \@entities);
	defer { $spectator->disconnect }
	my $watchEnd = time + $RECORD_SECONDS + int($delay) + $SPECTATOR_EXTRA_SECONDS;

	$server->removeRecording($DEMO_NAME);
	$server->run('tv_stoprecord');
	$spectator->watch($SETTLE_SECONDS);
	$server->run("tv_record demos/$DEMO_NAME");
	defer { $server->run('tv_stoprecord') }
	$spectator->watch($SETTLE_SECONDS);
	my $respawnsBefore = count($server->etf2lLog, $RESPAWNED);
	$spectator->watch($RESTART_AFTER_SECONDS - $SETTLE_SECONDS);
	$server->run('mp_restartround 1');
	$spectator->watch(max(0, $RECORD_SECONDS - $RESTART_AFTER_SECONDS));
	my $tailLinesBefore = count($server->etf2lLog, $TAIL_LINE);
	$server->run('tv_stoprecord');

	# The tail's end, for its check against the demo.
	my @tailEnds = $server->etf2lLog =~ /$TAIL_END_RE/g;
	my $tailEnd  = @tailEnds > $tailLinesBefore ? $tailEnds[-1] : undef;

	$spectator->watchUntil($watchEnd);
	return {respawnsBefore => $respawnsBefore, tailEnd => $tailEnd, seen => $spectator->seen};
}

# The director's status once it runs the planned rigs, or after waiting for
# them.
sub plannedStatus () {
	my $deadline = time + $STATUS_SECONDS;
	while (time < $deadline) {
		my $status = $server->run('sm_etf2l_director status');
		return $status if $status =~ /Camera rigs: planned/;
		sleep($RETRY_SECONDS);
	}
	return $server->run('sm_etf2l_director status');
}

# The planned rigs' entities from the status: "rig.pair" => [camera, look].
sub plannedEntities ($text) {
	my ($line) = $text =~ /Planned rig entities[^:]*: ([^\n]*)/;
	return () unless defined $line;
	my %pairs;
	while ($line =~ /(\d+)\.(\d+)=(\d+)\/(\d+)/g) {
		$pairs{"$1.$2"} = [ $3, $4 ];
	}
	return %pairs;
}

# The rewritten demo and its director events, once it parses and has any.
sub directorEventsWithin ($seconds) {
	my $deadline = time + $seconds;
	while (1) {
		my ($candidate, @events) = readDirectorEvents();
		return ($candidate, @events) if @events || time > $deadline;
		sleep($RETRY_SECONDS);
	}
}

sub readDirectorEvents () {
	try {
		my $candidate = Etf2lDirector::Test::Demo->new(file => $server->fetch("demos/$DEMO_NAME.dem"));
		return ($candidate, $candidate->directorEvents);
	}
	catch ($error) {
		note("no demo to read yet: $error");
		return;
	}
}

# How many of the log's planned poses the demo has at their tick, and those
# it has elsewhere.
sub compareLogPoses ($windows, $rigs, $poses) {
	my ($compared, @wrong) = (0);
	foreach my $window ($windows->@*) {
		foreach my $line (grep { $_->{rig} == $window->{rig} && $window->{first} <= $_->{tick} && $_->{tick} <= $window->{last} } $rigs->@*) {
			foreach my $pose ([ $window->{camera}, $line->{origin} ], [ $window->{look}, $line->{look} ]) {
				my ($entity, $point) = $pose->@*;
				my $found = $poses->{$entity}{$line->{tick} + $cut->offset};
				next unless defined $found;
				$compared++;
				my $want = Games::TF2::Demo::Vector->new(x => $point->[0], y => $point->[1], z => $point->[2] - $VIEW_HEIGHT);
				push @wrong, "tick $line->{tick} entity $entity at $found, planned $want" if $found->distance($want) > $LOG_TOLERANCE;
			}
		}
	}
	return ($compared, @wrong);
}

# How many frames the spectator got of the planned shots on air are as in the
# demo, and those that are not.
sub compareLive ($windows, $seen, $poses) {
	my ($compared, @wrong) = (0);
	foreach my $window ($windows->@*) {
		foreach my $entity ($window->{camera}, $window->{look}) {
			my $frames = $seen->{$entity} // {};
			foreach my $tick (sort { $a <=> $b } keys $frames->%*) {
				my $found = $poses->{$entity}{$tick + $cut->offset};
				next unless $window->{first} <= $tick && $tick <= $window->{last} && defined $found;
				$compared++;
				push @wrong, "tick $tick entity $entity seen at $frames->{$tick}, in the demo at $found" if $found->distance($frames->{$tick}) > $FRAME_TOLERANCE;
			}
		}
	}
	return ($compared, @wrong);
}

sub seenSummary ($seen, @windows) {
	my %ticks = map  { $_ => 1 } map { keys $_->%* } values $seen->%*;
	my @ticks = sort { $a <=> $b } keys %ticks;
	my $range = @ticks ? " from $ticks[0] to $ticks[-1]" : '';
	my $onAir = join(', ', map { "$_->{first}-$_->{last}" } @windows);
	return 'the spectator saw the entities at ' . scalar(@ticks) . " ticks$range; the planned shots were on air at $onAir";
}

# A check with its detail: a note when it passes, a diagnostic when it fails.
sub verify ($passed, $name, $detail) {
	ok($passed, $name);
	$passed ? note($detail) : diag($detail);
	return $passed;
}

sub count ($text, $phrase) {
	return scalar(() = $text =~ /\Q$phrase\E/g);
}

sub shown (@items) {
	return @items > $SHOWN ? @items[ 0 .. $SHOWN - 1 ] : @items;
}

__END__

=head1 NAME

t/e2e.t - End-to-end test of the director's cut in the demo

=head1 SYNOPSIS

	docker compose -f server/compose.yaml up -d --build
	prove -v t/e2e.t

=head1 DESCRIPTION

Runs against a server with SourceTV, a twelve bot match, the extensions
tf2director, demoadddata and stvcameras, the etf2l plugin and the director
with the config of F<tests/e2e/cfg/sourcemod/etf2l-director.cfg> (debug lines
in the ETF2L log). A run takes about two minutes.

The test records C<demos/e2e-director.dem> for 60 seconds while the
director cuts and restarts the round 15 seconds into the recording. A
headless SourceTV spectator (L<Games::TF2::Server::SourceTV>) watches the
planned rigs' entities from before the recording until 20 seconds past its
stop plus C<tv_delay>, in one session; the test is single-threaded, so the
spectator is polled in short slices between the RCON steps. After the stop
demoadddata rewrites the demo; the test copies it and the director's timeline
log out of the server's container and reads the demo with
L<Games::TF2::Demo>.

Only what needs the real game server is checked here; the plugin's own logic
is tested with sm-runner in F<tests/>. The checks:

=over

=item * tf2director, demoadddata, stvcameras and the director run;

=item * the director runs the planned rigs (within 30 seconds) with their
twelve entity pairs, which the spectator tracks; the test bails out
otherwise;

=item * the demo parses after its rewrite and has director events (within 30
seconds); the test bails out otherwise;

=item * every shot of the timeline log is in the demo at the demo tick it
frames, one demo tick offset for all, within 5 ticks of the recording's
start, as the event its kind broadcasts (first person and chase on the
target, a rig's camera looking at its look entity, a fixed camera at the
shot's position), and there are no other director events;

=item * a shot is in the demo at tick 0;

=item * the round restart kept the rigs' entities (no switch to the causal
rigs for respawned ones in the ETF2L log) and its rollout shows both teams;

=item * planned shots went on air, and in the demo each planned rig's
entities stand at the planned poses of the timeline log while it is on air;

=item * the spectator saw the planned rigs' entities where the demo has
them, in every frame it got while a planned shot was on air;

=item * the shots of the recording's last C<tv_delay> seconds, decided at
its stop, are in the log and in the demo;

=item * the director logged no errors in SourceMod's error logs meanwhile.

=back

The director steps' cost on the game thread is printed as a note. The test
sets C<tv_maxrate> to 0 for the spectator's signon and restores it.

=head1 ENVIRONMENT

Without these the test uses the local test server of
F<server/compose.yaml>. The server's files (demos and logs) are read in its
container with C<docker exec> and C<docker cp>, locally as in CI.

=over

=item ETF2L_DIRECTOR_E2E_HOST, ETF2L_DIRECTOR_E2E_PORT, ETF2L_DIRECTOR_E2E_PASSWORD

RCON: default 127.0.0.1, 27815 and stvprobe.

=item ETF2L_DIRECTOR_E2E_ADDRESS

The address SourceTV is reached on, not 127.0.0.1, which it ignores; default
the IPv4 address of eth0.

=item ETF2L_DIRECTOR_E2E_STV_PORT

The SourceTV port; default the RCON port plus 5.

=item ETF2L_DIRECTOR_E2E_TABLES

A demo the server recorded, for its send tables; without it the test records
C<demos/e2e-director-tables.dem> and copies it out of the container.

=item ETF2L_DIRECTOR_E2E_CONTAINER

The server's container; default etf2l-director-test.

=back

=cut
