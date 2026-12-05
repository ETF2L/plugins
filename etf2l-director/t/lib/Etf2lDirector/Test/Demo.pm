# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lDirector::Test::Demo {
	use Games::TF2::Demo;
	use Readonly;

	Readonly my %DIRECTOR_EVENTS => map { $_ => 1 } qw(hltv_chase hltv_fixed);
	Readonly my $ORIGIN          => 'DT_BaseEntity.m_vecOrigin';

	field $file :param;

	# The director's events (hltv_chase and hltv_fixed) in the order of the
	# demo, as hashes of their demo tick, name and fields.
	method directorEvents () {
		my $demo   = Games::TF2::Demo->new(file => $file, entities => 0, temp_entities => 0, sounds => 0);
		my $items  = $demo->items(kinds => ['GameEvent']);
		my @events = ();
		while (defined(my $event = $items->next)) {
			next unless $DIRECTOR_EVENTS{$event->name};
			push @events, {tick => $event->demo_tick, name => $event->name, fields => $event->values};
		}
		return @events;
	}

	# The entities' origins in every frame with entities in which they are
	# in the demo: {entity => {demo tick => origin}}.
	method poses (@entities) {
		my $demo    = Games::TF2::Demo->new(file => $file, temp_entities => 0, sounds => 0);
		my $handler = Etf2lDirector::Test::Demo::Nothing->new;
		my %poses   = ();
		while ($demo->step($handler)) {
			next unless $demo->last_frame_type eq 'Packet';
			foreach my $index (@entities) {
				my $entity = $demo->entity($index);
				my $origin = $entity && $entity->prop($ORIGIN);
				$poses{$index}{$demo->last_frame_tick} = $origin if defined $origin;
			}
		}
		return \%poses;
	}
}

class Etf2lDirector::Test::Demo::Nothing :does(Games::TF2::Demo::Handler) { }

1;

__END__

=head1 NAME

Etf2lDirector::Test::Demo - The demo the director's end-to-end test recorded

=head1 SYNOPSIS

	my $demo   = Etf2lDirector::Test::Demo->new( file => 'e2e-director.dem' );
	my @events = $demo->directorEvents;
	my $poses  = $demo->poses( 514, 547 );

=head1 DESCRIPTION

Reads a demo with L<Games::TF2::Demo>. Both methods die like it when the demo
cannot be read.

=head1 METHODS

=head2 directorEvents

The demo's C<hltv_chase> and C<hltv_fixed> events in order, as hashes of
C<tick> (the demo tick), C<name> and C<fields> (the event's values under the
engine's key names: C<target1>, C<target2>, C<distance>, C<ineye>, C<posx>,
...).

=head2 poses

The origins (L<Games::TF2::Demo::Vector>) of the entities of those indexes
in every packet frame in which the demo has them,
C<{entity =E<gt> {demo tick =E<gt> origin}}>.

=cut
