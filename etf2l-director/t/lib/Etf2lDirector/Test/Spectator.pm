# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lDirector::Test::Spectator {
	use Games::TF2::Server::SourceTV;
	use Readonly;
	use Time::HiRes qw(time);

	Readonly my $POLL_MILLISECONDS => 50;
	Readonly my $SIGNON_SECONDS    => 60;

	field $address  :param;
	field $tables   :param;
	field $entities :param;
	field $server;
	field $signonTick;
	field %seen;

	ADJUST {
		$server = Games::TF2::Server::SourceTV->new(address => $address, tables => $tables, name => 'etf2l-director e2e');
		$server->subscribe(map { (entity => $_) } $entities->@*);
		my $deadline = time + $SIGNON_SECONDS;
		while ($server->phase ne 'in_game') {
			die "SourceTV at $address: no signon within $SIGNON_SECONDS seconds\n" if time > $deadline;
			$self->_poll;
		}
	}

	# Follows SourceTV for that many seconds, remembering the entities'
	# origins in every frame it is sent.
	method watch ($seconds) {
		my $deadline = time + $seconds;
		$self->_poll while time < $deadline;
		return $self;
	}

	# Follows SourceTV until that time (of Time::HiRes).
	method watchUntil ($deadline) {
		return $self->watch($deadline - time);
	}

	# What SourceTV sent of the entities: {entity => {server tick => origin}},
	# only the frames in which an entity was there.
	method seen () {
		return \%seen;
	}

	method disconnect () {
		$server->disconnect('done') unless $server->phase eq 'disconnected';
		return $self;
	}

	method _poll () {
		die "SourceTV at $address disconnected\n" if $server->phase eq 'disconnected';
		foreach my $event ($server->poll($POLL_MILLISECONDS)) {

			# The signon's snapshot comes before the frames SourceTV sends in its
			# rhythm.
			$signonTick = $event->tick if $event isa Games::TF2::Server::Event::InGame;
			next unless $event isa Games::TF2::Server::Event::EntityFrame;
			next unless defined $signonTick && $event->tick > $signonTick;
			foreach my $entity (grep { $_->present } $event->entities) {
				my $origin = $entity->props->{m_vecOrigin};
				$seen{$entity->index}{$event->tick} = $origin if defined $origin;
			}
		}
		return;
	}
}

1;

__END__

=head1 NAME

Etf2lDirector::Test::Spectator - A headless SourceTV spectator of the planned rigs' entities

=head1 SYNOPSIS

	my $spectator = Etf2lDirector::Test::Spectator->new( address => '172.20.0.2:27820', tables => 'server.dem', entities => [ 514, 547 ] );
	$spectator->watch(2);
	my $origin = $spectator->seen->{514}{1923};

=head1 DESCRIPTION

Connects to SourceTV with L<Games::TF2::Server::SourceTV>, subscribes the
entities by index and waits for the signon to complete. It remembers the
origin of every entity in every frame SourceTV sends while C<watch> runs;
between calls the connection stands still, so calls should follow each other
closely. The signon's snapshot is left out.

=head1 METHODS

=head2 watch, watchUntil

Follows SourceTV for that many seconds, or until a time of
L<Time::HiRes/time>; returns the spectator.

=head2 seen

The origins SourceTV sent, C<{entity =E<gt> {server tick =E<gt> origin}}>,
each a L<Games::TF2::Demo::Vector>; frames without the entity are left out.

=head2 disconnect

Leaves SourceTV.

=cut
