#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of etf2l-demo-additions-inputs against a running server
# with all five plugins, such as tf2-mini-server. Headless players send user
# and console commands while SourceTV records; the test reads inputs/* back
# from the demos. See the POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib", "$RealBin/../tools/lib";

use List::Util qw(all any);
use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;

use DemoAdditions::Test::Server;

Readonly my $FORWARD         => 8;
Readonly my $ATTACK          => 1;
Readonly my $FORWARD_SPEED   => 450.0;
Readonly my $HOLD_SECONDS    => 1.5;
Readonly my $ANGLE_TOLERANCE => 0.01;
Readonly my %NOTHING_UNKNOWN => ('inputs/inputs' => 0, 'inputs/commands' => 0, 'inputs/timing' => 0);

# Longer than the default sv_player_usercommand_timeout of 3 seconds, a
# cheat cvar that RCON cannot lower.
Readonly my $SILENCE_MS    => 6000;
Readonly my $PAUSE_SECONDS => 3;

# SourceTV writes the unpause a few ticks after the game runs again.
Readonly my $UNPAUSE_TICKS => 8;
Readonly my $PISTOL_CLASS  => 'CTFPistol_Scout';

my $server = DemoAdditions::Test::Server->new;
my %before = $server->rcon->set_cvars(tf_allow_server_hibernation => 0, sm_etf2l_demoadd_inputs_angles => 0);
defer {
	$server->run('tv_stoprecord');
	$server->leaveAll;
	$server->rcon->set_cvars(%before);
}

subtest 'changed commands'  => \&checkChangedCommands;
subtest 'full mode'         => \&checkFullMode;
subtest 'console commands'  => \&checkConsoleCommands;
subtest 'timing and pauses' => \&checkTimingAndPauses;

done_testing;

sub checkChangedCommands () {
	my $player = spawn('e2e inputs', 'scout');

	# Another class, so that the only scout pistol is the player's.
	my $leaver = spawn('e2e leaver', 'soldier');
	defer { $server->leave($player); }
	my ($userId, $leaverId) = map { $server->userId($_) } ('e2e inputs', 'e2e leaver');
	$player->controls(buttons => $FORWARD);
	$server->pass($HOLD_SECONDS);

	$server->record('e2e-inputs-changes');
	$server->pass($HOLD_SECONDS);
	$player->controls(buttons => $FORWARD | $ATTACK);
	$server->pass($HOLD_SECONDS);
	my ($pistol) = $player->entitiesOf($PISTOL_CLASS);
	$player->controls(buttons => $FORWARD | $ATTACK, weapon_select => $pistol // 0);
	$server->pass($HOLD_SECONDS);
	$player->controls;
	$server->pass($HOLD_SECONDS);
	$server->leave($leaver);
	my $demo = $server->stop('e2e-inputs-changes');

	ok(defined $pistol, 'the player is sent its pistol');
	my $read    = $demo->reader->inputs;
	my @inputs  = grep { $_->player->user == $userId } $read->inputs->@*;
	my ($start) = grep { $_->tick == 0 } @inputs;
	ok(defined $start && $start->mask == $FORWARD, 'the demo starts with the held forward key at tick 0');
	is($start->move->[0], $FORWARD_SPEED, 'with the forward movement') if defined $start;
	is($start->player->name, 'e2e inputs', 'and the player\'s name') if defined $start;

	# The weapon switch is sent with one command: the next one changes the
	# weapon back to none.
	is(
		[ map { [ $_->mask, $_->weapon ] } @inputs ],
		[ [ $FORWARD, 0 ], [ $FORWARD | $ATTACK, 0 ], [ $FORWARD | $ATTACK, $pistol ], [ $FORWARD | $ATTACK, 0 ], [ 0, 0 ] ],
		'one record per change, none while a key is held, the weapon switch with the weapon entity'
	);
	ok((all { !$_->isFull && !defined $_->angles } @inputs), 'changed records without the full flag and the angles');
	is($read->unknownRecords, {%NOTHING_UNKNOWN}, 'every record of a format the tools know');
	my @leaving = grep { $_->player->user == $leaverId } $read->left->@*;
	ok(@leaving && $leaving[-1]->tick > 0, 'a player who left gets an empty record');
	return;
}

sub checkFullMode () {
	my $player = spawn('e2e full', 'scout');
	defer { $server->leave($player); }
	my $userId = $server->userId('e2e full');
	my %angles = $server->rcon->set_cvars(sm_etf2l_demoadd_inputs_angles => 1);
	defer { $server->rcon->set_cvars(%angles); }
	$player->controls(view_angles => [ 10, 45, 0 ]);

	$server->record('e2e-inputs-full');
	$server->pass($HOLD_SECONDS);
	my $demo   = $server->stop('e2e-inputs-full');
	my $read   = $demo->reader(include_angles => 1, players => [$userId])->inputs;
	my @inputs = grep { $_->tick > 0 } $read->inputs->@*;

	# The demo keeps every record, also several of a player in one tick.
	ok(@inputs > 30, 'records of commands that changed nothing, about one per tick') or diag(scalar @inputs);
	ok((all { $_->isFull } @inputs),                                                                                   'full records with the full flag');
	ok((all { abs($_->angles->[0] - 10) < $ANGLE_TOLERANCE && abs($_->angles->[1] - 45) < $ANGLE_TOLERANCE } @inputs), 'with the exact view angles');
	my @numbers = map { $_->commandNumber } @inputs;
	ok((all { $numbers[$_] == $numbers[ $_ - 1 ] + 1 } 1 .. $#numbers), 'every command, its number one up from the last');
	ok((all { $_->tickCount > 0 } @inputs),                             'with the tick count');
	is($read->unknownRecords, {%NOTHING_UNKNOWN}, 'every record of a format the tools know');
	return;
}

sub checkConsoleCommands () {
	my $player = spawn('e2e commands', 'scout');
	defer { $server->leave($player); }
	my $userId = $server->userId('e2e commands');

	$server->record('e2e-inputs-commands');
	$server->pass(1);
	$player->command('voicemenu 0 1')->command('say not listed')->command('taunt');
	$server->pass(1);
	my $demo     = $server->stop('e2e-inputs-commands');
	my $read     = $demo->reader(players => [$userId])->inputs;
	my @commands = map { [ $_->command, $_->arguments ] } $read->commands->@*;

	is(\@commands, bag { item [ 'voicemenu', '0 1' ]; item [ 'taunt', '' ]; end }, 'listed commands with their arguments, nothing else');
	is($read->unknownRecords->{'inputs/commands'}, 0, 'of a table version the tools know');
	return;
}

sub checkTimingAndPauses () {
	my $player = spawn('e2e timing', 'scout');
	defer { $server->leave($player); }
	my $userId = $server->userId('e2e timing');
	my %timing = $server->rcon->set_cvars(sv_pausable => 1);
	defer {
		$player->command('unpause');
		$server->pass(1);
		$server->rcon->set_cvars(%timing);
	}
	$player->controls(buttons => $FORWARD);

	$server->record('e2e-inputs-timing');
	$server->pass(1);
	$player->silence($SILENCE_MS);
	$server->pass($SILENCE_MS / 1000 + 1);
	$player->command('setpause');
	$server->pass($PAUSE_SECONDS);
	$player->command('unpause');
	$server->pass(1);
	my $demo   = $server->stop('e2e-inputs-timing');
	my $read   = $demo->reader(players => [$userId])->inputs;
	my @timing = $read->timing->@*;

	ok(@timing,                                         'ticks with too many or too few commands are written');
	is($read->unknownRecords->{'inputs/timing'}, 0,     'timing records of a format the tools know');
	ok((any { $_->isNullCommand } @timing),             'the null commands of a silent player are flagged');
	ok((any { $_->commands == 0 } @timing),             'with no command of the player in that tick');
	is(scalar $demo->pauses->@*, 1, 'the demo has the pause') or return;
	my ($from, $to) = $demo->pauses->[0]->@{qw(from to)};

	# SourceTV records frames through a pause or none at all, varying from
	# run to run; without frames the pause has no length and nothing can
	# lie within it.
	my $end     = $to - $UNPAUSE_TICKS;
	my @records = grep { $_->table eq 'inputs/inputs' || $_->table eq 'inputs/timing' } $demo->reader->records->@*;
	ok((all { $_->tick <= $from || $_->tick > $end } @records), 'nothing is written during the pause')
	  or diag(join "\n", "pause from $from to $to:", map { $_->tick . ' ' . $_->table . ' ' . unpack('H*', $_->data) } grep { $_->tick > $from && $_->tick <= $to } @records);
	return;
}

# A player on red as that class.
sub spawn ($name, $class) {
	my $player = $server->join(name => $name);
	$player->command('jointeam red');
	$server->pass(1);
	$player->command("joinclass $class");
	$server->pass(2);
	return $player;
}

__END__

=head1 NAME

inputs.t - End-to-end test of etf2l-demo-additions-inputs

=head1 SYNOPSIS

	server/mini.sh && prove -v t/inputs.t

=head1 DESCRIPTION

Headless scouts on red send user commands and console commands while
SourceTV records; the test reads C<inputs/inputs>, C<inputs/commands> and
C<inputs/timing> back from the demos with the tools of F<tools/>. It sets C<tf_allow_server_hibernation
0> and restores every cvar it changes.

=over

=item changed commands

A held forward key is the state at demo tick 0; adding attack, the pistol's
switch (and the next command without one) and releasing both write one
record each, read with the player's name; every record is a changes record
without the angles, and every record of the demo of a format the tools know
(the leaver is a soldier, so that the only scout pistol is the player's); a
player who leaves gets an empty record.

=item full mode

With C<sm_etf2l_demoadd_inputs_angles 1>, read with the angles, a full
record for every command, about one per tick, with the exact view angles,
command numbers without a gap and the tick count.

=item console commands

C<voicemenu 0 1> and C<taunt> are written with their arguments, C<say> is
not; the table's version is one the tools know.

=item timing and pauses

A player silent for longer than C<sv_player_usercommand_timeout> (3 seconds
by default; a cheat cvar that RCON cannot lower) gets ticks written with
the null command flag and no command of its own (timing records of a format
the tools know); while the player's
C<setpause> holds the game (C<sv_pausable 1>) until its C<unpause>, the demo
has the pause and no record of C<inputs/inputs> or C<inputs/timing> lies
within it, but for the last 8 ticks: SourceTV writes the unpause a few ticks
after the game runs again. SourceTV records frames through a pause or none at
all, varying from run to run; a pause without frames has no length.

=back

=head1 ENVIRONMENT

See L<DemoAdditions::Test::Server>: C<ETF2L_DEMO_ADDITIONS_E2E_HOST>,
C<_PORT>, C<_PASSWORD>, C<_ADDRESS>, C<_TABLES> and C<_CONTAINER>, with the
defaults of C<server/mini.sh>.

=cut
