#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use JSON::MaybeXS ();
use Test2::V0;

use Games::TF2::DemoAdditions::Inputs;
use Records qw(record decodeWith);

# attack, forward and an unnamed bit 30
my $MASK = 1 | 1 << 3 | 1 << 30;

sub changes ($tick, $mask = $MASK) {
	return record(tick => $tick, table => 'inputs/inputs', data => pack('C C V C v f<3', 1, 0, $mask, 201, 314, 450, -450, 0));
}

sub full ($tick, $mask = $MASK, $number = 90214) {
	return record(tick => $tick, table => 'inputs/inputs', data => pack('C C V C v f<3 f<3 s<2 V V', 1, 1, $mask, 0, 0, 450, 0, 0, 10, 45, 0, -3, 4, $number, 120347));
}

sub decode ($records, %args) {
	return decodeWith('Games::TF2::DemoAdditions::Inputs', $records, %args);
}

subtest 'records' => sub {
	my $commandsVersion = record(table => 'inputs/commands', key => '.version', data => '1');
	my $command         = record(tick => 8, table => 'inputs/commands', data => "voicemenu\t0 0");
	my $timing          = record(tick => 9, table => 'inputs/timing', data => pack('C C C V v', 1, 1, 3, 90214, 1));
	my $inputs          = decode([ $commandsVersion, changes(7), $command, $timing, record(tick => 10, table => 'inputs/inputs') ]);

	my $input = $inputs->inputs->[0];
	is($input->buttons, [ 'attack', 'forward', 'bit30' ], 'buttons by name, an unnamed bit as bit<n>');
	is([ $input->mask, $input->impulse, $input->weapon, $input->move->[0] ], [ $MASK, 201, 314, 450 ], 'mask, impulse, weapon and movement');
	is($input->angles, undef, 'a changes record has no angles');
	is([ map { $_->tick } $inputs->left->@* ], [10], 'an empty record is a player who left');
	is([ $inputs->commands->[0]->command, $inputs->commands->[0]->arguments ], [ 'voicemenu', '0 0' ], 'a console command');
	my $tick = $inputs->timing->[0];
	is([ $tick->tick, $tick->commands, $tick->lastCommand, $tick->skipped, $tick->isNullCommand, $tick->isReplayedCommand ], [ 8, 3, 90214, 1, 1, 0 ], 'timing describes the tick before its frame');
	is($inputs->unknownRecords, {'inputs/inputs' => 0, 'inputs/commands' => 0, 'inputs/timing' => 0}, 'nothing unknown');

	my $json = JSON::MaybeXS->new(convert_blessed => 1)->decode(JSON::MaybeXS->new(convert_blessed => 1)->encode($inputs));
	is($json->{inputs}[0], hash { field tick => 7; field time => 0.105; field player => {user => 12, name => 'dave', steamid => '[U:1:42]', bot => JSON::MaybeXS::false}; field move => [ 450, -450, 0 ]; etc }, 'JSON with the player inline');
	is($json->{demo}{map}, 'cp_test', 'and the demo');
};

subtest 'full records' => sub {
	my @records = (full(1), full(2), full(3, 1), full(4, 1));
	is(scalar decode(\@records, include_angles => 1)->inputs->@*, 4, 'with the angles every record is kept');
	my $withAngles = decode(\@records, include_angles => 1)->inputs->[0];
	is([ $withAngles->angles, $withAngles->mouse, $withAngles->commandNumber, $withAngles->tickCount ], [ [ 10, 45, 0 ], [ -3, 4 ], 90214, 120347 ], 'with angles, mouse, command number and tick count');

	my @reduced = decode(\@records)->inputs->@*;
	is([ map { $_->tick } @reduced ], [ 1, 3 ], 'without them only the changes are kept');
	is($reduced[0]->angles, undef, 'without the angles');
	is([ map { $_->tick } decode([ full(1), record(tick => 2, table => 'inputs/inputs'), full(3) ])->inputs->@* ], [ 1, 3 ], 'a player who comes back starts anew');
};

subtest 'unknown records' => sub {
	my $inputs = decode([
		record(table => 'inputs/inputs', data => pack('C C V', 2, 0, 0)),
		record(table => 'inputs/inputs', data => substr(changes(1)->data, 0, 20)),
		record(table => 'inputs/inputs', key => 'x', data => changes(1)->data),
		record(table => 'inputs/commands', data => "taunt\t"),
		record(table => 'inputs/timing', data => pack('C C C V v', 9, 0, 0, 0, 0)),
	]);
	is($inputs->unknownRecords, {'inputs/inputs' => 3, 'inputs/commands' => 1, 'inputs/timing' => 1}, 'other versions, sizes, keys and a commands table without its version, by table');
};

subtest 'filters' => sub {
	my @records = (changes(5), record(tick => 6, key => '15', table => 'inputs/inputs', data => changes(6)->data), changes(9));
	is([ map { $_->tick } decode(\@records, players => ['[U:1:77]'])->inputs->@* ], [6],   'by player');
	is([ map { $_->tick } decode(\@records, from => 6, to => 8)->inputs->@* ],        [6],   'by tick');
};

done_testing;
