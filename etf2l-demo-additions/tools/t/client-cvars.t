#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use Test2::V0;

use Games::TF2::DemoAdditions::ClientCvars;
use Records qw(record decodeWith);

my $VERSION = record(table => 'client-cvars/answers', key => '.version', data => '1');

subtest 'answers' => sub {
	my @records = ($VERSION, record(table => 'client-cvars/answers', data => "fov_desired\tok\t90"), record(table => 'client-cvars/answers', data => "cl_predict\tunanswered\t"));
	my $cvars   = decodeWith('Games::TF2::DemoAdditions::ClientCvars', \@records);
	is([ map { [ $_->cvar, $_->status, $_->value ] } $cvars->cvars->@* ], [ [ 'fov_desired', 'ok', '90' ], [ 'cl_predict', 'unanswered', '' ] ], 'cvar, status and value');
	is($cvars->unknownRecords, {'client-cvars/answers' => 0}, 'nothing unknown');
};

subtest 'unknown answers' => sub {
	my @answers = map { record(table => 'client-cvars/answers', data => $_) } ("fov_desired\tmaybe\t1", "fov_desired\tok", "\tok\t1");
	is(decodeWith('Games::TF2::DemoAdditions::ClientCvars', [ $VERSION, @answers ])->unknownRecords->{'client-cvars/answers'}, 3, 'an unknown status, too few fields, no cvar');
	is(decodeWith('Games::TF2::DemoAdditions::ClientCvars', [ record(table => 'client-cvars/answers', data => "a\tok\t1") ])->unknownRecords->{'client-cvars/answers'}, 1, 'a table without its version');
};

done_testing;
