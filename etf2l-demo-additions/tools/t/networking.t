#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib";

use Test2::V0;

use Games::TF2::DemoAdditions::Networking;
use Records qw(record decodeWith);

my $DATA = pack 'C C (f< f<)6 V V V f< V', 1, 1, 0.021, 0.034, 0.020, 0.033, 0, 0.01, 0, 0, 5120, 20480, 66, 66, 80000, 66, 66, 0.0152, 80000;

subtest 'samples' => sub {
	my $networking = decodeWith('Games::TF2::DemoAdditions::Networking', [ record(table => 'networking/samples', data => $DATA) ]);
	my $sample     = $networking->samples->[0];
	is([ $sample->isSdr, $sample->isTimingOut ], [ 1, 0 ], 'the flags');
	is([ map { sprintf '%.3f', $_ } $sample->latency->@{qw(in out)}, $sample->loss->{out} ], [ '0.021', '0.034', '0.010' ], 'the flows in and out');
	is([ $sample->dataRate, $sample->cmdrate, $sample->updaterate, $sample->rate ], [ 80000, 66, 66, 80000 ], 'rates and client settings');
	is($sample->TO_JSON->{interp}, 0.0152, 'cl_interp in the JSON');
};

subtest 'unknown samples' => sub {
	my @records = map { record(table => 'networking/samples', data => $_) } ('', substr($DATA, 0, 20), pack('C', 9) . substr($DATA, 1));
	is(decodeWith('Games::TF2::DemoAdditions::Networking', \@records)->unknownRecords, {'networking/samples' => 3}, 'other sizes and versions');
};

done_testing;
