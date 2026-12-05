#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of etf2l-demo-additions-hitscan against a running
# server with all five plugins, such as tf2-mini-server. A headless scout
# shoots, then a bot match fights while SourceTV records; the test reads
# hitscan/shots and hitscan/hits back from the demos. See the POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib", "$RealBin/../tools/lib";

use List::Util qw(all any);
use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;

use DemoAdditions::Test::Server;

Readonly my $ATTACK             => 1;
Readonly my $SCATTERGUN         => 16;
Readonly my @AIM                => (5, 90, 0);
Readonly my $AIM_TOLERANCE      => 3;
Readonly my $BOTS               => 12;
Readonly my $BOTS_SECONDS       => 15;
Readonly my $FIGHT_SECONDS      => 40;
Readonly my $HEAD_START_SECONDS => 10;
Readonly my $NO_BOTS_SECONDS    => 15;

my $server = DemoAdditions::Test::Server->new;
my %before = $server->rcon->set_cvars(
	tf_allow_server_hibernation   => 0,
	sm_etf2l_demoadd_hitscan_bots => 0,
	tf_bot_quota_mode             => 'normal',
	tf_bot_quota                  => 0,
);
defer {
	$server->run('tv_stoprecord');
	$server->leaveAll;
	$server->run('tf_bot_kick all');
	$server->rcon->set_cvars(%before);
}

subtest 'player shots'          => \&checkPlayerShots;
subtest 'bot shots and pairing' => \&checkBotMatch;

done_testing;

sub checkPlayerShots () {
	my $player = $server->join(name => 'e2e hitscan');
	defer { $server->leave($player); }
	my $userId = $server->userId('e2e hitscan');
	$player->command('jointeam red');
	$server->pass(1);
	$player->command('joinclass scout');
	$server->pass(2);

	$server->record('e2e-hitscan-player');
	$player->controls(buttons => $ATTACK, view_angles => [@AIM]);
	$server->pass(3);
	$player->controls(view_angles => [@AIM]);
	$server->pass(0.5);
	my $demo  = $server->stop('e2e-hitscan-player');
	my $read  = $demo->reader(players => [$userId])->hitscan;
	my @shots = $read->shots->@*;

	ok(@shots >= 3, 'the scout\'s shots are written') or diag(scalar @shots);
	is($read->unknownRecords->{'hitscan/shots'}, 0, 'shots of a format the tools know');
	ok((all { $_->weaponId == $SCATTERGUN && $_->mode == 0 } @shots),                                                 'with the scattergun\'s weapon id and primary fire');
	ok((all { abs($_->angles->[0] - $AIM[0]) < $AIM_TOLERANCE && abs($_->angles->[1] - $AIM[1]) < $AIM_TOLERANCE } @shots), 'aimed where the player looks');
	my @numbers = map { $_->commandNumber } @shots;
	ok((all { $numbers[$_] > $numbers[ $_ - 1 ] } 1 .. $#numbers),               'from rising command numbers');
	ok((all { $_->commandTick > 0 && $_->serverTick > 0 } @shots),               'with the command\'s tick count and the server tick');
	ok((all { $_->avgLatency >= 0 && $_->latency >= 0 && $_->lerp >= 0 } @shots), 'latencies and interpolation are not negative');
	return;
}

sub checkBotMatch () {

	# Bots join and fight only with a human on the server.
	my $watcher = $server->join(name => 'e2e hitscan watcher');
	defer { $server->leave($watcher); }
	$watcher->command('jointeam spectator');
	$server->pass(1);
	my %bots = $server->rcon->set_cvars(tf_bot_quota => $BOTS);
	defer {
		$server->rcon->set_cvars(%bots);
		$server->run('tf_bot_kick all');
	}
	$server->waitFor("$BOTS bots", $BOTS_SECONDS, sub { botIds() == $BOTS });
	my %isBot = map { $_ => 1 } botIds();

	# On a map that has just started, the first human starts the wait for
	# players, and the round restart after it respawns the bots.
	$server->run('mp_waitingforplayers_cancel 1');
	$server->pass($HEAD_START_SECONDS);

	my $demo;
	{
		my %withBots = $server->rcon->set_cvars(sm_etf2l_demoadd_hitscan_bots => 1);
		defer { $server->rcon->set_cvars(%withBots); }
		$server->record('e2e-hitscan-bots');
		$server->pass($FIGHT_SECONDS);
		$demo = $server->stop('e2e-hitscan-bots');
	}
	my $read = $demo->reader->hitscan;

	ok((any { $isBot{ $_->player->user } && $_->player->isBot } $read->shots->@*), 'with sm_etf2l_demoadd_hitscan_bots 1 the bots\' shots are written, as bots');
	my @bullets = grep { $_->kind eq 'bullet' && $_->commandNumber != 0 } $read->hits->@*;
	ok(@bullets > 0, 'bullet hits are written') or return;
	is($read->unknownRecords, {'hitscan/shots' => 0, 'hitscan/hits' => 0}, 'shots and hits of a format the tools know, with a known kind');
	my @unpaired = grep { !defined $_->shot } @bullets;
	is(scalar @unpaired, 0, 'every bullet hit has its shot, by the shooter\'s command number')
	  or diag(join ' ', map { $_->tick . ':' . $_->player->user . '/' . $_->commandNumber } @unpaired);

	$server->record('e2e-hitscan-no-bots');
	$server->pass($NO_BOTS_SECONDS);
	my $quiet      = $server->stop('e2e-hitscan-no-bots');
	my $quietRead  = $quiet->reader;
	my @botRecords = grep { $isBot{ $_->player->user } } $quietRead->hitscan->shots->@*, $quietRead->hitscan->hits->@*;

	# The inputs plugin writes the bots' commands: attacking bots fight on.
	my @attacks = grep {
		my $input = $_;
		$isBot{ $input->player->user } && any { $_ eq 'attack' } $input->buttons->@*
	} $quietRead->inputs->inputs->@*;
	ok(@attacks > 0, 'the bots still fight while the second demo records');
	is(scalar @botRecords, 0, 'with sm_etf2l_demoadd_hitscan_bots 0 the bots\' shots and hits are left out');
	return;
}

# The user ids of the bots, SourceTV left out.
sub botIds () {
	return grep { defined } map { /^#\s+(\d+)\s+"(?!SourceTV")[^"]*"\s+BOT\s/ ? $1 : undef } split /\n/, $server->run('status');
}

__END__

=head1 NAME

hitscan.t - End-to-end test of etf2l-demo-additions-hitscan

=head1 SYNOPSIS

	server/mini.sh && prove -v t/hitscan.t

=head1 DESCRIPTION

A headless scout shoots, then twelve bots fight while SourceTV records; the
test reads C<hitscan/shots> and C<hitscan/hits> back from the demos with the
tools of F<tools/>. It sets
C<tf_allow_server_hibernation 0> and C<tf_bot_quota_mode normal>, kicks the
bots at its end and restores every cvar it changes.

=over

=item player shots

A scout holding attack for 3 seconds has at least 3 shots of a format the
tools know, with the scattergun's weapon id (16) in primary fire, aimed
within 3 degrees of its view angles, from rising command numbers, with the
command's tick count, the server tick and latencies and interpolation not
negative.

=item bot shots and pairing

With a spectator on the server (bots join and fight only with a human
there), C<tf_bot_quota 12>, the wait for players cancelled
(C<mp_waitingforplayers_cancel 1>: on a map that has just started, the round
restart after it respawns the bots) and 10 seconds for the bots to leave
their spawn, with C<sm_etf2l_demoadd_hitscan_bots 1> a 40 second
recording has shots of bots (marked as bots) and bullet hits; every shot and
hit is of a format the tools know, with a known kind, and every bullet hit
pairs with a shot of the same shooter by its command number. With C<sm_etf2l_demoadd_hitscan_bots 0>
a 15 second recording of the same fight, in which the bots attack (their
commands in C<inputs/inputs> have the attack button), has no shot and no
hit of a bot.

=back

=head1 ENVIRONMENT

See L<DemoAdditions::Test::Server>: C<ETF2L_DEMO_ADDITIONS_E2E_HOST>,
C<_PORT>, C<_PASSWORD>, C<_ADDRESS>, C<_TABLES> and C<_CONTAINER>, with the
defaults of C<server/mini.sh>.

=cut
