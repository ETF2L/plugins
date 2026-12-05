# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Games::TF2::DemoAdditions::Time {
	use Carp qw(croak);
	use POSIX qw(floor);
	use Readonly;

	Readonly my $NUMBER   => qr/[0-9]+(?:\.[0-9]+)?/;
	Readonly my $UNITS    => qr/\A(?:($NUMBER)h)?(?:($NUMBER)m)?(?:($NUMBER)s)?\z/;
	Readonly my $CLOCK    => qr/\A(?:([0-9]+):)?([0-9]+):($NUMBER)\z/;
	Readonly my %SECONDS_OF => (hours => 3600, minutes => 60, seconds => 1);

	field $tick    :param = undef;
	field $seconds :param = undef;

	# A tick ("4711"), seconds ("90s", "90.5s"), units ("1m30s", "1h2m") or a
	# clock ("1:30", "1:02:30"); dies for anything else.
	sub parse ($class, $text) {
		croak 'no time given' unless defined $text && length $text;
		return $class->new(tick => 0 + $text) if $text =~ /\A[0-9]+\z/;
		if (my @parts = $text =~ $UNITS) {
			return $class->new(seconds => secondsOf(@parts)) if grep { defined } @parts;
		}
		if (my @parts = $text =~ $CLOCK) {
			return $class->new(seconds => secondsOf(@parts));
		}
		croak "'$text' is no tick (4711) and no time (90s, 1m30s, 1:30)";
	}

	sub secondsOf ($hours, $minutes, $seconds) {
		return ($hours // 0) * $SECONDS_OF{hours} + ($minutes // 0) * $SECONDS_OF{minutes} + ($seconds // 0);
	}

	# The demo tick: a time counts from the demo's start, rounded down to its
	# tick.
	method tickAt ($tickInterval) {
		return $tick if defined $tick;
		croak 'a time needs the demo\'s tick interval' unless $tickInterval > 0;
		return floor($seconds / $tickInterval + 1e-9);
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Time - A tick or a time of the command line

=head1 SYNOPSIS

	my $from = Games::TF2::DemoAdditions::Time->parse('1m30s');
	say $from->tickAt(0.015);    # 6000

=head1 DESCRIPTION

A point of a demo as the C<from> and C<to> filters take it: a plain number
is a demo tick, anything else a time from the demo's start in seconds
(C<90s>, C<90.5s>), in units (C<1m30s>, C<1h2m>) or as a clock (C<1:30>,
C<1:02:30>).

=head1 METHODS

=head2 parse

	my $time = Games::TF2::DemoAdditions::Time->parse($text);

Dies for text that is none of the forms above.

=head2 tickAt

	my $tick = $time->tickAt($tickInterval);

The demo tick, a time rounded down to its tick.

=cut
