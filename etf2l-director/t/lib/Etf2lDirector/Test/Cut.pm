# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lDirector::Test::Cut {
	use List::Util qw(any);
	use Readonly;

	# Demo tick 0 is the recording's first tick, within a few ticks of the
	# server tick the log's recording line carries.
	Readonly my $OFFSET_SPREAD => 5;

	# A chase shot's distance; a rig's camera is at distance 0.
	Readonly my $CHASE_DISTANCE => 96;

	# The fixed cameras' positions are whole units in the event.
	Readonly my $POSITION_TOLERANCE => 1;

	field $shots         :param;
	field $events        :param;
	field $recordingTick :param;
	field $offset        :reader;
	field @cut;
	field @missing;

	ADJUST {
		my @offsets = (-$recordingTick - $OFFSET_SPREAD .. -$recordingTick + $OFFSET_SPREAD);
		my $best    = $offsets[0];
		foreach my $candidate (@offsets) {
			$best = $candidate if $self->_found($candidate) > $self->_found($best);
		}
		$offset  = $best;
		@cut     = $self->_expectedCut($offset);
		@missing = $self->_missing(@cut);
	}

	# The shots that go into the demo with their demo tick, [tick, shot]
	# each: those at a tick from 0 on, and the last one before the
	# recording at tick 0.
	method cut () {
		return @cut;
	}

	# The shots of the cut without their event, [tick, shot] each.
	method missing () {
		return @missing;
	}

	method found () {
		return @cut - @missing;
	}

	# The ticks of the demo's events that frame no shot. The shot on air at
	# the start may have been decided before the log was opened: it is at
	# demo tick 0 then.
	method strays () {
		my %shotTicks = map  { $_->[0]    => 1 } @cut, [0];
		my %strays    = map  { $_->{tick} => 1 } grep { !$shotTicks{$_->{tick}} } $events->@*;
		my @ticks     = sort { $a <=> $b } keys %strays;
		return @ticks;
	}

	# The planned shots on air with their entities from the demo's events,
	# hashes of the rig, its camera and look entity and the first and last
	# server tick; the last shot lasts until the log's last tick.
	method plannedWindows ($plannedRigFirst, $lastTick) {
		my %chases = map { $_->{tick} => $_ } grep { $_->{name} eq 'hltv_chase' } $events->@*;
		my @windows;
		foreach my $index (0 .. $shots->$#*) {
			my $shot = $shots->[$index];
			next unless $shot->{kind} eq 'rig' && $shot->{rig} >= $plannedRigFirst;
			my $event = $chases{$shot->{broadcast_tick} + $offset};
			next unless $event;
			my $next = $shots->[ $index + 1 ];
			push @windows,
			  {
				rig    => $shot->{rig},
				camera => $event->{fields}{target1},
				look   => $event->{fields}{target2},
				first  => $shot->{broadcast_tick},
				last   => $next ? $next->{broadcast_tick} - 1 : $lastTick,
			  };
		}
		return @windows;
	}

	method _found ($candidate) {
		my @placed  = $self->_expectedCut($candidate);
		my @missing = $self->_missing(@placed);
		return @placed - @missing;
	}

	method _expectedCut ($candidate) {
		my @placed = map  { [ $_->{broadcast_tick} + $candidate, $_ ] } $shots->@*;
		my @before = grep { $_->[0] < 0 } @placed;
		my @after  = grep { $_->[0] >= 0 } @placed;
		unshift @after, [ 0, $before[-1][1] ] if @before && !any { $_->[0] == 0 } @after;
		return @after;
	}

	# The shots whose tick has no event, or whose last event at the tick is
	# not the one the shot broadcasts.
	method _missing (@placed) {
		my %lastEvent = map { $_->{tick} => $_ } $events->@*;
		return grep { !$lastEvent{$_->[0]} || !_broadcasts($_->[1], $lastEvent{$_->[0]}) } @placed;
	}

	# Whether the event is the one the shot broadcasts: first person and
	# chase on the target, a rig's camera looking at its look entity, a
	# fixed camera at the shot's position.
	sub _broadcasts ($shot, $event) {
		my $fields = $event->{fields};
		if ($shot->{kind} eq 'fixed') {
			return 0 unless $event->{name} eq 'hltv_fixed';
			my @event = @$fields{qw(posx posy posz)};
			return !any { abs($event[$_] - $shot->{position}[$_]) > $POSITION_TOLERANCE } 0 .. 2;
		}
		return 0 unless $event->{name} eq 'hltv_chase';
		return $fields->{target1} == $shot->{target} && $fields->{ineye} == 1 if $shot->{kind} eq 'first_person';
		return $fields->{target1} == $shot->{target} && $fields->{ineye} == 0    && $fields->{distance} == $CHASE_DISTANCE if $shot->{kind} eq 'chase';
		return $fields->{ineye} == 0                 && $fields->{distance} == 0 && $fields->{target2} != 0;
	}
}

1;

__END__

=head1 NAME

Etf2lDirector::Test::Cut - The director's shots of a timeline log against a demo's director events

=head1 SYNOPSIS

	my $cut = Etf2lDirector::Test::Cut->new( shots => [ $timeline->shots ], events => [ $demo->directorEvents ], recordingTick => $timeline->recording->{tick} );
	say $cut->found, ' shots at offset ', $cut->offset;
	say 'missing at ', $_->[0] foreach $cut->missing;

=head1 DESCRIPTION

Places the shots of the log at demo ticks (broadcast tick plus an offset)
and compares them with the C<hltv_chase> and C<hltv_fixed> events of the
demo (L<Etf2lDirector::Test::Demo/directorEvents>). The offset is the one of
the eleven around minus the recording's server tick under which most shots
are in the demo; the first of them on a tie.

=head1 METHODS

=head2 offset

The demo tick minus the server tick.

=head2 cut, missing, found

The shots that go into the demo, those without their event (both as
C<[demo tick, shot]>), and how many have it. A shot has its event when the
last event at its tick is the one it broadcasts: first person (C<ineye> 1)
and chase (C<ineye> 0, distance 96) on its target, a rig's camera (distance
0) looking at a look entity, a fixed camera within a unit of its position.

=head2 strays

The ticks of events that frame no shot, tick 0 aside.

=head2 plannedWindows

The planned rigs' shots (rigs from the given first planned rig on) that are
in the demo, as hashes of C<rig>, C<camera> and C<look> (the entities of its
event) and C<first> and C<last> server tick on air.

=cut
