# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Games::TF2::DemoAdditions::Demo {
	field $map          :param :reader;
	field $server       :param :reader;
	field $ticks        :param :reader;
	field $seconds      :param :reader;
	field $tickInterval :param(tick_interval) :reader;

	method TO_JSON () {
		return {map => $map, server => $server, ticks => $ticks, seconds => $seconds, tick_interval => $tickInterval};
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Demo - What a demo is

=head1 SYNOPSIS

	my $demo = $reader->demo;
	say $demo->map, ', ', $demo->seconds, ' seconds';

=head1 DESCRIPTION

The demo's C<map>, the C<server>'s name, its length in C<ticks> and
C<seconds> from its header and the C<tickInterval> (seconds per tick) of its
server info.

=head1 METHODS

=head2 map, server, ticks, seconds, tickInterval

As above.

=head2 TO_JSON

C<{map, server, ticks, seconds, tick_interval}>.

=cut
