#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use Test2::V0;

use Games::TF2::DemoAdditions::Filter;
use Games::TF2::DemoAdditions::Player;
use Records qw(player);

my $unknown = Games::TF2::DemoAdditions::Player->unknown(20);

subtest 'players' => sub {
	foreach my $form ('[U:1:42]', 'STEAM_0:0:21', 'STEAM_1:0:21', '76561197960265770', '12') {
		my $filter = Games::TF2::DemoAdditions::Filter->new(players => [$form]);
		ok($filter->keeps(0, player(12)),   "$form matches the player");
		ok(!$filter->keeps(0, player(15)),  "$form does not match another");
	}
	my $byId = Games::TF2::DemoAdditions::Filter->new(players => ['20']);
	ok($byId->keeps(0, $unknown), 'a player without an entry matches by user id');
	ok(!Games::TF2::DemoAdditions::Filter->new(players => ['[U:1:42]'])->keeps(0, $unknown), 'but not by SteamID');
	ok(Games::TF2::DemoAdditions::Filter->new(players => ['15'])->keeps(0, player(12), player(15)), 'one of several players is enough');
	like(dies { Games::TF2::DemoAdditions::Filter->new(players => ['dave']) }, qr/no user id and no SteamID/, 'a name is refused');
};

subtest 'ticks' => sub {
	my $filter = Games::TF2::DemoAdditions::Filter->new(from => 10, to => 20);
	is([ map { $filter->keeps($_, player(12)) ? 1 : 0 } 9, 10, 20, 21 ], [ 0, 1, 1, 0 ], 'from and to are inclusive');
	ok(Games::TF2::DemoAdditions::Filter->new->isEmpty, 'without arguments the filter keeps everything');
};

done_testing;
