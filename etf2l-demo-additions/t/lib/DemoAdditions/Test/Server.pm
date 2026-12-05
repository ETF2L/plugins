# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class DemoAdditions::Test::Server {
	use Capture::Tiny  qw(capture);
	use File::Basename qw(dirname);
	use File::Spec;
	use File::Temp qw(tempdir);
	use Readonly;
	use Time::HiRes qw(sleep time);

	use Games::TF2::Server::Rcon;

	use DemoAdditions::Test::Demo;
	use DemoAdditions::Test::Player;

	Readonly my $PREFIX          => 'ETF2L_DEMO_ADDITIONS_E2E_';
	Readonly my $LOCAL_PORT      => 27015;
	Readonly my $LOCAL_PASSWORD  => 'cipass';
	Readonly my $LOCAL_CONTAINER => 'etf2l-demo-additions-mini';
	Readonly my $SERVER_GAME     => '/home/tf2/server/tf';
	Readonly my $SERVER_DEMOS    => "$SERVER_GAME/demos";
	Readonly my $POLL_SECONDS    => 0.05;
	Readonly my $STOP_SECONDS    => 1;
	Readonly my $FIRST_STEAM_ID  => 76561197960265729;
	Readonly my $MAP_SECONDS     => 90;
	Readonly my $FOREVER_MS      => 86400000;

	field $rcon :reader;
	field $address;
	field $tables;
	field $container;
	field $scratch;
	field @players;
	field $nextSteamId = $FIRST_STEAM_ID;

	ADJUST {
		my $port = $ENV{"${PREFIX}PORT"} // $LOCAL_PORT;
		$rcon = Games::TF2::Server::Rcon->new(
			host     => $ENV{"${PREFIX}HOST"} // '127.0.0.1',
			port     => $port,
			password => $ENV{"${PREFIX}PASSWORD"} // $LOCAL_PASSWORD,
		);
		$address   = ($ENV{"${PREFIX}ADDRESS"} // _localAddress()) . ':' . $port;
		$tables    = $ENV{"${PREFIX}TABLES"}    // File::Spec->catfile(dirname(__FILE__), qw(.. .. .. .. server .cache tables.dem));
		$container = $ENV{"${PREFIX}CONTAINER"} // $LOCAL_CONTAINER;
		die "Server: no tables demo at $tables (run server/mini.sh or set ${PREFIX}TABLES)\n" unless -f $tables;
		$scratch = tempdir(CLEANUP => 1);
		$self->_docker('exec', $container, 'mkdir', '-p', $SERVER_DEMOS);
	}

	# Runs an RCON command and returns what the server printed.
	method run ($command) {
		return $rcon->run($command);
	}

	# Starts SourceTV's recording demos/<name>.dem, removing an older one.
	method record ($name) {
		$rcon->run('tv_stoprecord');
		$self->_docker('exec', $container, 'rm', '-f', "$SERVER_DEMOS/$name.dem");
		my $reply = $rcon->run("tv_record demos/$name");
		die "Server: tv_record did not start: $reply\n" unless $reply =~ /Recording SourceTV demo/;
		return;
	}

	# Stops the recording and reads the demo. None of the plugins adds events
	# or poses, so demoadddata does not rewrite the demo after the stop.
	method stop ($name) {
		$rcon->run('tv_stoprecord');
		$self->pass($STOP_SECONDS);
		my $path = "$scratch/$name.dem";
		$self->_docker('cp', "$container:$SERVER_DEMOS/$name.dem", $path);
		return DemoAdditions::Test::Demo->new(file => $path);
	}

	# A player that joined the server; it is polled whenever the test waits.
	method join (%options) {
		my $player = DemoAdditions::Test::Player->new(
			address  => $address,
			tables   => $tables,
			steam_id => '' . $nextSteamId++,
			%options,
		);
		push @players, $player;
		$self->waitFor("$options{name} in the game", $MAP_SECONDS, sub { $player->inGame });
		return $player;
	}

	method leave ($player) {
		$player->disconnect;
		$self->pass($STOP_SECONDS);
		@players = grep { $_ != $player } @players;
		$player->close;
		return;
	}

	method leaveAll () {
		$self->leave($players[0]) while @players;
		return;
	}

	# Lets a player fall silent for good, as a killed client: it sends
	# nothing more, not even a disconnect, and is no longer polled. The
	# test closes it when done.
	method abandon ($player) {
		$player->silence($FOREVER_MS);
		$player->poll;
		@players = grep { $_ != $player } @players;
		return;
	}

	# Lets that many seconds pass, polling every player meanwhile.
	method pass ($seconds) {
		my $deadline = time + $seconds;
		while (time < $deadline) {
			my @live = grep { $_->connected } @players;
			$_->poll foreach @live;
			sleep($POLL_SECONDS) unless @live;
		}
		return;
	}

	method waitFor ($what, $seconds, $isThere) {
		my $deadline = time + $seconds;
		until ($isThere->()) {
			die "no $what within $seconds seconds\n" if time > $deadline;
			$self->pass($POLL_SECONDS * 2);
		}
		return;
	}

	# The user id of the player of that name, from status.
	method userId ($name) {
		my ($player) = grep { $_->name eq $name } $rcon->status->players;
		die "Server: no player $name in status\n" unless $player;
		return $player->user_id;
	}

	method map () {
		return $rcon->status->map;
	}

	# Changes the map and waits until it runs and every player is back in the
	# game.
	method changeMap ($map) {
		my %changesBefore = map { $_ => $_->levelChanges } @players;
		$rcon->run("changelevel $map");
		$self->waitFor(
			"the map $map",
			$MAP_SECONDS,
			sub {
				$self->map eq $map && (grep { $_->levelChanges == $changesBefore{$_} || !$_->inGame } @players) == 0;
			}
		);
		return;
	}

	# The SHA-256 of a file of the server, by its path below the game
	# directory, as 64 lowercase hex digits.
	method sha256 ($path) {
		my ($digest) = $self->_docker('exec', $container, 'sha256sum', "$SERVER_GAME/$path") =~ /^([0-9a-f]{64})/;
		die "Server: no SHA-256 of $path\n" unless defined $digest;
		return $digest;
	}

	# Runs docker and returns its output.
	method _docker (@arguments) {
		my ($stdout, $stderr, $exit) = capture { system('docker', @arguments) };
		die "Server: docker @arguments failed: $stderr\n" unless $exit == 0;
		return $stdout;
	}

	sub _localAddress () {
		my ($stdout, $stderr, $exit) = capture { system('ip', '-4', '-o', 'addr', 'show', 'eth0') };
		my ($local) = $stdout =~ /inet (\d+\.\d+\.\d+\.\d+)/;
		die "Server: no IPv4 address of eth0 (set ${PREFIX}ADDRESS): $stderr\n" unless defined $local;
		return $local;
	}
}

1;

__END__

=head1 NAME

DemoAdditions::Test::Server - The server the end-to-end tests drive

=head1 SYNOPSIS

	my $server = DemoAdditions::Test::Server->new;
	my $player = $server->join( name => 'e2e inputs' );
	$server->record('e2e-inputs');
	$server->pass(3);
	my $demo = $server->stop('e2e-inputs');

=head1 DESCRIPTION

Reads the configuration from the environment (see the tests' POD), with the
defaults of the local mini-server of C<server/mini.sh>. It runs RCON
commands, records demos and copies them out of the server's container, and
connects players, which it polls whenever the test waits. Dies when the
server or its container cannot be reached.

=head1 METHODS

=head2 run, rcon

An RCON command; the L<Games::TF2::Server::Rcon> it runs on, for its cvar
methods (C<cvar>, C<set_cvars>).

=head2 record, stop

Starts SourceTV's recording (stopping one a failed check left running) of C<demos/E<lt>nameE<gt>.dem>; stops it and
returns the demo as L<DemoAdditions::Test::Demo>.

=head2 sha256

The SHA-256 of a file of the server, by its path below the game directory,
as 64 lowercase hex digits; read in the server's container.

=head2 join, leave, leaveAll, abandon

Connects a L<DemoAdditions::Test::Player> (its options are those of
C<Games::TF2::Server::Player>, without address, tables and steam_id) and
waits until it is in the game; disconnects players; lets a player fall
silent for good without a disconnect, as a killed client (the caller closes
it).

=head2 pass, waitFor

Lets time pass while polling the players; waits until a condition holds,
dying after the given seconds.

=head2 userId, map, changeMap

A player's user id from C<status>; the current map; a level change that
waits for the new map and until every player went through the level change
and is back in the game.

=cut
