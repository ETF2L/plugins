#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use Test2::V0;

use Games::TF2::DemoAdditions::Record;
use Games::TF2::DemoAdditions::Time;
use Games::TF2::DemoAdditions::Values qw(float32 seconds);
use Records qw(record);

subtest 'single floats' => sub {
	is(float32(unpack 'f<', pack 'f<', 0.021),  0.021,  'the fewest digits that read back as the single float');
	is(float32(unpack 'f<', pack 'f<', 450),    450,    'a whole number');
	is(float32(unpack 'f<', pack 'f<', 0.0152), 0.0152, 'cl_interp');
	is(seconds(4711, 0.015), 70.665, 'the seconds of a tick');
};

subtest 'text fields' => sub {
	my $record = record(table => 'inputs/commands', data => "voicemenu\t0\\t1\\\\n\\x");
	is([ $record->fields ], [ 'voicemenu', "0\t1\\n\\x" ], 'split at tabs, escapes undone, other backslashes kept');
	is([ record(table => 'x', data => '')->fields ], [], 'an empty record has no fields');
	is(record(table => 'x', key => '12')->user,     12,    'a numeric key is a user id');
	is(record(table => 'x', key => 'cvar:a')->user, undef, 'another key is none');
};

subtest 'ticks and times' => sub {
	my %tickOf = ('4711' => 4711, '90s' => 6000, '90.5s' => 6033, '1m30s' => 6000, '1h2m' => 248000, '1:30' => 6000, '1:02:30' => 250000);
	is(Games::TF2::DemoAdditions::Time->parse($_)->tickAt(0.015), $tickOf{$_}, "$_ is tick $tickOf{$_}") foreach sort keys %tickOf;
	like(dies { Games::TF2::DemoAdditions::Time->parse($_) }, qr/no tick/, "'$_' is refused") foreach ('1m30', 'abc', '1:3x', 's');
};

done_testing;
