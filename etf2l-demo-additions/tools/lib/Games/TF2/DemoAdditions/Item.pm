# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

role Games::TF2::DemoAdditions::Item {
	field $tick   :param :reader;
	field $time   :param :reader;
	field $player :param :reader;

	# The players the item is about, for the player filter: its player, and
	# the victim of an item that has one.
	method players () { return ($player, $self->can(q(victim)) ? $self->victim : ()) }

	# The fields every item starts its JSON with.
	method itemJson () {
		return (tick => $tick, time => $time, player => $player);
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Item - The tick, time and player of an item

=head1 SYNOPSIS

	class My::Item :does(Games::TF2::DemoAdditions::Item) {
		method TO_JSON () { return { $self->itemJson, value => 1 } }
	}

=head1 DESCRIPTION

The role of everything the readers decode from a record: its demo C<tick>,
its C<time> in seconds from the demo's start and the
L<Games::TF2::DemoAdditions::Player> who wrote it.

=head1 METHODS

=head2 tick, time, player

As above.

=head2 players

The players the item is about, for L<Games::TF2::DemoAdditions::Filter>: the
player; a hit adds its victim.

=head2 itemJson

C<(tick =E<gt> ..., time =E<gt> ..., player =E<gt> ...)>, for a C<TO_JSON>.

=cut
