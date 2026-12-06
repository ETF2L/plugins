#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of etf2l-demo-additions-networking against a running
# server with all five plugins, such as tf2-mini-server. Headless players
# stay connected, fall silent and get killed while SourceTV records; the test
# reads networking/samples back from the demos. See the POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib", "$RealBin/../tools/lib";

use List::Util qw(all any max);
use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;

use DemoAdditions::Test::Server;

Readonly my $TICKS_PER_SECOND => 66.67;
Readonly my $GAP_TOLERANCE    => 3;
Readonly my $SHORT_INTERVAL   => 0.5;
Readonly my $SILENCE_MS       => 6000;
Readonly my $DROP_TIMEOUT     => 10;
Readonly my %USER_INFO        => (cl_cmdrate => '66', cl_updaterate => '66', rate => '80000', cl_interp => '0.0152');

my $server = DemoAdditions::Test::Server->new;
my %before = $server->rcon->set_cvars(tf_allow_server_hibernation => 0, sm_etf2l_demoadd_networking_interval => 1.0, sm_etf2l_demoadd_networking_include_sdr => 1);
defer {
	$server->run('tv_stoprecord');
	$server->leaveAll;
	$server->rcon->set_cvars(%before);
}

subtest 'samples'         => \&checkSamples;
subtest 'interval change' => \&checkIntervalChange;
subtest 'timing out'      => \&checkTimingOut;

done_testing;

sub checkSamples () {
	my @players = map { $server->join(name => $_, user_info => {%USER_INFO}) } ('e2e net 1', 'e2e net 2');
	defer { $server->leave($_) foreach @players; }
	my @userIds = map { $server->userId($_->name) } @players;
	$server->pass(2);

	$server->record('e2e-networking-samples');
	$server->pass(4.5);
	my $demo = $server->stop('e2e-networking-samples');

	foreach my $userId (@userIds) {
		my $read    = $demo->reader(players => [$userId])->networking;
		my @samples = $read->samples->@*;
		ok((any { $_->tick == 0 } @samples), "user $userId has a sample at demo tick 0");
		is([ steadyGaps(@samples) ], array { all_items within($TICKS_PER_SECOND, $GAP_TOLERANCE); etc }, "user $userId is sampled once a second");
		ok(@samples >= 4, "user $userId has a sample every second of the recording") or diag(scalar @samples);
		is($read->unknownRecords, {'networking/samples' => 0}, 'samples of a format the tools know');
		ok((all { !$_->isSdr } @samples), 'a directly connected player is not on SDR');
		ok((all { $_->latency->{in} >= 0 && $_->latency->{out} >= 0 && $_->avgLatency->{in} >= 0 && $_->avgLatency->{out} >= 0 } @samples), 'latencies are not negative');
		ok((all { inUnit($_->loss) && inUnit($_->choke) } @samples),                                                                         'loss and choke lie between 0 and 1');
		ok((all { $_->dataRate > 0 } @samples),                                                                                              'with the data rate');
		is([ map { [ $_->cmdrate, $_->updaterate, $_->rate ] } @samples ], array { all_items [ 66, 66, 80000 ]; etc }, "the client's cl_cmdrate, cl_updaterate and rate");
		ok((all { abs($_->interp - 0.0152) < 1e-6 } @samples), "the client's cl_interp");
	}
	return;
}

sub checkIntervalChange () {
	my $player = $server->join(name => 'e2e net interval', user_info => {%USER_INFO});
	defer { $server->leave($player); }
	my $userId   = $server->userId('e2e net interval');
	my %interval = $server->rcon->set_cvars(sm_etf2l_demoadd_networking_interval => 1.0);
	defer { $server->rcon->set_cvars(%interval); }

	$server->record('e2e-networking-interval');
	$server->pass(3.5);
	$server->rcon->set_cvars(sm_etf2l_demoadd_networking_interval => $SHORT_INTERVAL);
	$server->pass(3);
	my $demo    = $server->stop('e2e-networking-interval');
	my @samples = $demo->reader(players => [$userId])->networking->samples->@*;
	my @gaps    = steadyGaps(@samples);

	ok(@gaps >= 6, 'samples at both intervals') or return;
	is([ @gaps[ 0 .. 1 ] ],   array { all_items within($TICKS_PER_SECOND,                   $GAP_TOLERANCE); etc }, 'a sample a second before the change');
	is([ @gaps[ -4 .. -1 ] ], array { all_items within($TICKS_PER_SECOND * $SHORT_INTERVAL, $GAP_TOLERANCE); etc }, 'two a second after it');
	return;
}

sub checkTimingOut () {

	# A client's net channel takes sv_timeout when it connects.
	my %timeout = $server->rcon->set_cvars(sv_timeout => $DROP_TIMEOUT);
	defer { $server->rcon->set_cvars(%timeout); }
	my $silent = $server->join(name => 'e2e net silent', user_info => {%USER_INFO});
	my $killed = $server->join(name => 'e2e net killed', user_info => {%USER_INFO});
	defer {
		$server->leave($silent);
		$killed->close;
	}
	my ($silentId, $killedId) = map { $server->userId($_) } ('e2e net silent', 'e2e net killed');

	$server->record('e2e-networking-timing-out');
	$server->pass(1);
	$silent->silence($SILENCE_MS);
	$server->abandon($killed);
	$server->waitFor('the drop of the killed player', $DROP_TIMEOUT + 10, sub { $server->run('status') !~ /"e2e net killed"/ });
	$server->pass(max(0, $SILENCE_MS / 1000 - $DROP_TIMEOUT) + 3);
	my $demo   = $server->stop('e2e-networking-timing-out');
	my @samples = $demo->reader(players => [ $silentId, $killedId ])->networking->samples->@*;
	my @silent  = grep { $_->player->user == $silentId } @samples;
	my @killed  = grep { $_->player->user == $killedId } @samples;
	ok(@silent && @killed, 'both players are sampled') or return;
	my $last = max(map { $_->tick } @silent);

	ok((any { $_->isTimingOut } @silent), 'a silent player is sampled as timing out');
	ok(!$silent[-1]->isTimingOut,         'and no longer once it talks again')
	  or diag(join ' ', map { $_->tick . ':' . ($_->isTimingOut ? 1 : 0) . ':' . sprintf('%.3f', $_->latency->{out}) } @silent);
	ok((any { $_->isTimingOut } @killed),                'a killed player is sampled as timing out');
	ok($killed[-1]->tick < $last - 2 * $TICKS_PER_SECOND, 'its samples stop once the server dropped it') or diag('killed ' . $killed[-1]->tick . ", last $last");
	return;
}

# The gaps between a player's samples in demo ticks, from the second sample
# on. The plugin counts its interval in engine time, the demo in ticks: the
# first gap, from the sample written as the recording starts, runs a few
# ticks long on a busy machine.
sub steadyGaps (@samples) {
	my @ticks = map { $_->tick } @samples;
	return map { $ticks[$_] - $ticks[ $_ - 1 ] } 2 .. $#ticks;
}

sub inUnit ($flow) {
	return (all { $_ >= 0 && $_ <= 1 } $flow->@{qw(in out)}) ? 1 : 0;
}

__END__

=head1 NAME

networking.t - End-to-end test of etf2l-demo-additions-networking

=head1 SYNOPSIS

	server/mini.sh && prove -v t/networking.t

=head1 DESCRIPTION

Headless players join with C<cl_cmdrate 66>, C<cl_updaterate 66>, C<rate
80000> and C<cl_interp 0.0152> while SourceTV records; the test reads
C<networking/samples> back from the demos with the tools of F<tools/>. It sets
C<tf_allow_server_hibernation 0> and restores every cvar it changes.

=over

=item samples

Two players each have a sample at demo tick 0 and then one a second (within
3 ticks, from the second sample on: the gap after the one at tick 0 runs a
few ticks long on a busy machine), of a format the tools know, not on SDR,
with latencies not negative, loss and choke between 0 and 1, a data rate and
the client's settings as it sent them.

=item interval change

Lowering C<sm_etf2l_demoadd_networking_interval> from 1 to 0.5 during the
recording turns a sample a second into two.

=item timing out

With C<sv_timeout 10>, a player silent for 6 seconds is sampled as timing out
and no longer once it talks again; a player that falls silent for good, as a
killed client, is sampled as timing out and its samples stop once the
server dropped it.

=back

=head1 ENVIRONMENT

See L<DemoAdditions::Test::Server>: C<ETF2L_DEMO_ADDITIONS_E2E_HOST>,
C<_PORT>, C<_PASSWORD>, C<_ADDRESS>, C<_TABLES> and C<_CONTAINER>, with the
defaults of C<server/mini.sh>.

=cut
