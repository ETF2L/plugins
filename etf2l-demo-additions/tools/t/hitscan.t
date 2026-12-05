#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use Test2::V0;

use Games::TF2::DemoAdditions::Hitscan;
use Records qw(record decodeWith);

sub shot ($tick, $command, $key = '12') {
	return record(tick => $tick, key => $key, table => 'hitscan/shots', data => pack('C C v C V f< f<3 f<2 V V V f< f< f<', 1, 1, 13, 0, 77, 0.0675, -1024.5, 310, 68, 10, 90, $command, 120347, 120349, 0.041, 0.043, 0.0303));
}

sub hit ($tick, $command, $kind = 0, $victim = 15) {
	return record(tick => $tick, table => 'hitscan/hits', data => pack('C C V C C f< V V', 1, $kind, $victim, 0, 1, 6, 1 << 20 | 2, $command));
}

sub decode ($records, %args) {
	return decodeWith('Games::TF2::DemoAdditions::Hitscan', $records, %args);
}

subtest 'shots and hits' => sub {
	my $hitscan = decode([ shot(1, 100), hit(1, 100), hit(2, 0, 1) ]);
	my $shot    = $hitscan->shots->[0];
	is([ $shot->weaponId, $shot->mode, $shot->seed, $shot->isCritical, $shot->commandNumber, $shot->serverTick ], [ 13, 0, 77, 1, 100, 120349 ], 'a shot');
	my ($bullet, $melee) = $hitscan->hits->@*;
	is([ $bullet->kind, $bullet->victim->name, $bullet->hitgroupName, $bullet->isCritical ], [ 'bullet', 'enemy', 'head', 1 ], 'a hit with its victim inline');
	is($bullet->shotIndex, 0, 'a bullet is paired with its shot');
	is($melee->kind, 'melee', 'another kind');
	ok(!exists $melee->TO_JSON->{shot}, 'which has no shot');
};

subtest 'pairing and filters' => sub {
	my @records = (shot(1, 100), shot(2, 101), shot(3, 101, '15'), hit(3, 101), hit(4, 102));
	is([ map { $_->shotIndex } decode(\@records)->hits->@* ], [ 1, undef ], 'by shooter and command number; none without a shot');
	is([ map { $_->shotIndex } decode(\@records, from => 2)->hits->@* ], [ 0, undef ], 'the index among the shots kept');
	is([ map { $_->shotIndex } decode(\@records, from => 3)->hits->@* ], [ undef, undef ], 'none when the shot is not kept');
	is(scalar decode([ hit(1, 0, 1, 15) ], players => ['[U:1:77]'])->hits->@*, 1, 'a hit is kept for its victim');
};

subtest 'unknown records' => sub {
	my $hitscan = decode([ record(table => 'hitscan/shots', data => 'x'), hit(1, 0, 9), record(table => 'hitscan/hits', key => 'x', data => hit(1, 0)->data) ]);
	is($hitscan->unknownRecords, {'hitscan/shots' => 1, 'hitscan/hits' => 2}, 'a wrong size, an unknown kind, no user id');
};

done_testing;
