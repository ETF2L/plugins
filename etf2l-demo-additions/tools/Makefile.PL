# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use ExtUtils::MakeMaker;

WriteMakefile(
	NAME               => 'Games::TF2::DemoAdditions',
	AUTHOR             => 'ETF2L Contributors, davenonymous',
	VERSION_FROM       => 'lib/Games/TF2/DemoAdditions.pm',
	ABSTRACT_FROM      => 'lib/Games/TF2/DemoAdditions.pm',
	LICENSE            => 'perl_5',
	MIN_PERL_VERSION   => '5.036',
	EXE_FILES          => ['bin/tf2-demo-additions'],
	CONFIGURE_REQUIRES => {'ExtUtils::MakeMaker' => 0},
	PREREQ_PM          => {
		'Feature::Compat::Try' => '0.05',
		'Games::TF2::Demo'     => '0.02',
		'Getopt::Pad'          => '0.06',
		'JSON::MaybeXS'        => '1.004',
		'Object::Pad'          => '0.800',
		'Readonly'             => '2.05',
	},
	TEST_REQUIRES => {'Test2::V0' => '0.000159'},
	META_MERGE    => {'meta-spec' => {version => 2}, no_index => {directory => ['t']}},
	test          => {TESTS => 't/*.t'},
);
