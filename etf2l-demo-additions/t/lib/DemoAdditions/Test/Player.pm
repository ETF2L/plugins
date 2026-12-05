# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class DemoAdditions::Test::Player {
	use Games::TF2::Server::Player;
	use Readonly;

	Readonly my $POLL_MILLISECONDS => 15;
	Readonly my $MAX_EDICTS        => 2048;

	field $address      :param;
	field $tables       :param;
	field $name         :param : reader;
	field $steam_id     :param;
	field $cvar_answers :param = {};
	field $user_info    :param = {};
	field $client;
	field $levelChanges = 0;

	ADJUST {
		$client = Games::TF2::Server::Player->new(
			address      => $address,
			tables       => $tables,
			name         => $name,
			steam_id     => $steam_id,
			cvar_answers => $cvar_answers,
			user_info    => $user_info,
		);
	}

	method poll () {
		foreach my $event ($client->poll($POLL_MILLISECONDS)) {
			$levelChanges++ if $event isa Games::TF2::Server::Event::LevelChange;
		}
		return $self;
	}

	method inGame () {
		return defined $client && $client->phase eq 'in_game';
	}

	method connected () {
		return defined $client && $client->phase ne 'disconnected';
	}

	method levelChanges () {
		return $levelChanges;
	}

	# The indexes of the entities of a class in the state the server's
	# messages built.
	method entitiesOf ($class) {
		return grep { my $entity = $client->entity($_); $entity && $entity->class_name eq $class } 1 .. $MAX_EDICTS - 1;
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

	method answer ($cvar, $answer) {
		$client->set_cvar_answer($cvar => $answer);
		return $self;
	}

	method disconnect () {
		$client->disconnect('done') if $self->connected;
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

DemoAdditions::Test::Player - A headless player of the end-to-end tests

=head1 SYNOPSIS

	my $player = $server->join( name => 'e2e', cvar_answers => { cl_interp => '0' } );
	$player->command('jointeam red')->controls( buttons => 8 );
	$server->pass(2);

=head1 DESCRIPTION

A L<Games::TF2::Server::Player>, made by L<DemoAdditions::Test::Server/join>,
which polls it. C<command>, C<controls>, C<silence> and C<answer> are the
client's C<send_command>, C<set_controls>, C<silence> and
C<set_cvar_answer>; C<entitiesOf> gives the indexes of the entities of a
class the player knows of; C<inGame> and C<connected> tell its phase,
C<levelChanges> counts the level changes it went through; C<close> lets the
connection go after C<disconnect>.

=cut
