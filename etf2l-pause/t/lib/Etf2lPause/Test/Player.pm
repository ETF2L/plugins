# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lPause::Test::Player {
	use Games::TF2::Server::Player;
	use List::Util qw(any);
	use Readonly;

	Readonly my $POLL_MILLISECONDS => 15;

	field $address  :param;
	field $tables   :param;
	field $name     :param :reader;
	field $steam_id :param;
	field $client;
	field @chat;

	ADJUST {
		$client = Games::TF2::Server::Player->new(
			address  => $address,
			tables   => $tables,
			name     => $name,
			steam_id => $steam_id,
		);
		$client->subscribe('chat');
	}

	method poll () {
		foreach my $event ($client->poll($POLL_MILLISECONDS)) {
			push @chat, $event->text if $event isa Games::TF2::Server::Event::Chat;
		}
		return $self;
	}

	method inGame () {
		return defined $client && $client->phase eq 'in_game';
	}

	method connected () {
		return defined $client && $client->phase ne 'disconnected';
	}

	# The texts of the chat lines the player got, in order.
	method chat () {
		return @chat;
	}

	method said ($text) {
		return any { index($_, $text) >= 0 } @chat;
	}

	method command ($command) {
		$client->send_command($command);
		return $self;
	}

	method controls (%controls) {
		$client->set_controls(%controls);
		return $self;
	}

	method silence ($milliseconds) {
		$client->silence($milliseconds);
		return $self;
	}

	# Disconnects and polls until the disconnect went out.
	method disconnect () {
		return $self unless $self->connected;
		$client->disconnect('done');
		$client->poll($POLL_MILLISECONDS) while $self->connected;
		return $self;
	}

	# Lets the connection go. Connections left to Perl's global destruction
	# crash it.
	method close () {
		undef $client;
		return;
	}
}

1;

__END__

=head1 NAME

Etf2lPause::Test::Player - A headless player of the end-to-end test

=head1 SYNOPSIS

	my $player = $server->connect('e2e');
	$server->waitUntil( 30, sub { $player->inGame } );
	$player->command('jointeam red')->command('say hi');
	$server->pass(2);
	say for $player->chat;

=head1 DESCRIPTION

A L<Games::TF2::Server::Player> subscribed to chat, made by
L<Etf2lPause::Test::Server/connect>, which polls it. C<command>, C<controls>
and C<silence> are the client's C<send_command>, C<set_controls> and
C<silence>; C<chat> gives the texts of the chat lines it got, C<said>
whether one of them contains a text; C<inGame> and C<connected> tell its
phase; C<disconnect> leaves cleanly, C<close> lets the connection go after
it.

=cut
