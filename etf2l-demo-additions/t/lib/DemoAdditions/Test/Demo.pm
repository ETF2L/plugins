# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class DemoAdditions::Test::Demo {
	use Games::TF2::Demo;
	use Games::TF2::DemoAdditions;

	field $file :param;
	field $reader;

	# The demo read by Games::TF2::DemoAdditions: once for the default
	# options, anew for others.
	method reader (%options) {
		return Games::TF2::DemoAdditions->new(file => $file, %options) if %options;
		$reader //= Games::TF2::DemoAdditions->new(file => $file);
		return $reader;
	}

	# The pauses of the game, as hashes of the demo ticks from and to.
	method pauses () {
		my $demo = Games::TF2::Demo->new(file => $file, entities => 0, temp_entities => 0, sounds => 0, summary => 1);
		$demo->run(DemoAdditions::Test::Demo::Nothing->new);
		return [ map { {from => $_->from, to => $_->to} } $demo->summary->pauses ];
	}
}

class DemoAdditions::Test::Demo::Nothing :does(Games::TF2::Demo::Handler) { }

1;

__END__

=head1 NAME

DemoAdditions::Test::Demo - A demo of the end-to-end tests

=head1 SYNOPSIS

	my $demo = DemoAdditions::Test::Demo->new( file => 'e2e-inputs.dem' );
	say $_->tick foreach $demo->reader->inputs->inputs->@*;
	my $full = $demo->reader( include_angles => 1 )->inputs;
	my ($pause) = $demo->pauses->@*;

=head1 DESCRIPTION

A demo the tests recorded. C<reader> reads it with
L<Games::TF2::DemoAdditions>, the tools of this project (the default reader
once, one with options each time); C<pauses> gives the pauses of the game
from L<Games::TF2::Demo>'s summary (hashes of the demo ticks C<from> and
C<to>). Both die like the readers when the demo cannot be read.

=cut
