#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use JSON::MaybeXS ();
use Test2::V0;

use Games::TF2::DemoAdditions::ServerInfo;
use Records qw(record decodeWith);

sub entry ($tick, $key, @fields) {
	return record(tick => $tick, key => $key, table => 'server-info/server', data => join "\t", @fields);
}

my @START = (
	entry(0, '.version', '1'),
	entry(0, 'map', 'cp_badlands'),
	entry(0, 'cvar:sv_cheats', '0'),
	entry(0, 'plugin:foo.smx', 'Foo.smx', 'Foo', '1.0', 'me', 'running', 'abc'),
	entry(0, 'extension:sdktools.ext', 'addons/sdktools.ext.so', ''),
	entry(0, 'cvar:gone', '1'),
	entry(0, 'cvar:gone'),
);

subtest 'start' => sub {
	my $server = decodeWith('Games::TF2::DemoAdditions::ServerInfo', \@START);
	is($server->info,                          {map => 'cp_badlands'}, 'the info');
	is($server->cvars,                         {sv_cheats => '0'},     'the cvars; a removed key is gone');
	is($server->plugins->{'Foo.smx'}->status,  'running',              'plugins by their file name');
	is($server->extensions->{'sdktools.ext'}->TO_JSON, {file => 'addons/sdktools.ext.so'}, 'an empty hash is left out');
	is($server->unknownRecords, {'server-info/server' => 0}, 'nothing unknown');
};

subtest 'changes' => sub {
	my @changes = (entry(9, 'cvar:sv_cheats', '1'), entry(10, 'plugin:foo.smx', 'Foo.smx', 'Foo', '1.1', 'me', 'running', ''), entry(11, 'extension:sdktools.ext'), entry(12, 'cvar:x', 'a', 'b'));
	my $server  = decodeWith('Games::TF2::DemoAdditions::ServerInfo', [ @START, @changes ]);
	my $json    = JSON::MaybeXS->new(convert_blessed => 1);
	my $changes = $json->decode($json->encode($server->changes));
	is($changes->[0], {tick => 9, time => 0.135, kind => 'cvar', name => 'sv_cheats', value => '1'}, 'a cvar');
	is($changes->[1], {tick => 10, time => 0.15, kind => 'plugin', name => 'Foo.smx', plugin => {name => 'Foo', version => '1.1', author => 'me', status => 'running'}}, 'a plugin');
	is($changes->[2], {tick => 11, time => 0.165, kind => 'extension', name => 'sdktools.ext', removed => JSON::MaybeXS::true}, 'a removed extension');
	is($server->unknownRecords->{'server-info/server'}, 1, 'fields that do not fit their key');
};

done_testing;
