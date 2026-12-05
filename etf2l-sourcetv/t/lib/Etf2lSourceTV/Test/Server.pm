# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lSourceTV::Test::Server {
	use Capture::Tiny qw(capture capture_merged);
	use Readonly;
	use Time::HiRes qw(sleep time);

	use Games::TF2::Server::Rcon;

	Readonly my $PREFIX            => 'ETF2L_SOURCETV_E2E_';
	Readonly my $LOCAL_PORT        => 27140;
	Readonly my $LOCAL_PASSWORD    => 'tf2dev';
	Readonly my $LOCAL_CONTAINER   => 'tf2-etf2l-sourcetv-test';
	Readonly my $GAME              => '/home/tf2/server/tf';
	Readonly my $POLL_SECONDS      => 0.5;
	Readonly my $SOURCETV_SECONDS  => 180;
	Readonly my $RCON_SECONDS      => 60;
	Readonly my $RECONNECT_SECONDS => 30;
	Readonly my $SOURCETV_ACTIVE   => qr/SourceTV broadcast active/;

	field %connection;
	field $rcon      :reader;
	field $container :reader;
	field $consoleStart = 0;

	ADJUST {
		%connection = (
			host     => $ENV{"${PREFIX}HOST"}     // '127.0.0.1',
			port     => $ENV{"${PREFIX}PORT"}     // $LOCAL_PORT,
			password => $ENV{"${PREFIX}PASSWORD"} // $LOCAL_PASSWORD,
		);
		$container = $ENV{"${PREFIX}CONTAINER"} // $LOCAL_CONTAINER;
	}

	# The game directory in the container.
	method game () {
		return $GAME;
	}

	# Restarts the server's container for a clean state and waits until
	# SourceTV broadcasts and RCON answers.
	method restart () {
		$self->_docker('restart', $container);
		$self->markConsole;
		die "Server: the test server did not start SourceTV within $SOURCETV_SECONDS seconds\n" unless $self->waitForConsole($SOURCETV_ACTIVE, $SOURCETV_SECONDS);
		$rcon = Games::TF2::Server::Rcon->wait_for_server(%connection, seconds => $RCON_SECONDS);
		return;
	}

	# A new RCON connection once the server answers again, after a map
	# change.
	method reconnect () {
		$rcon = Games::TF2::Server::Rcon->wait_for_server(%connection, seconds => $RECONNECT_SECONDS);
		return;
	}

	# Runs an RCON command and returns what the server printed.
	method run ($command) {
		die "Server: not connected, restart first\n" unless defined $rcon;
		return $rcon->run($command);
	}

	# Runs a command in the container and returns its exit code.
	method inContainer (@command) {
		my (undef, undef, $exit) = capture { system('docker', 'exec', $container, @command) };
		return $exit >> 8;
	}

	# Whether a path exists in the container.
	method hasFile ($path) {
		return $self->inContainer('test', '-e', $path) == 0;
	}

	# The console lines from here on count. The mark counts lines: the times
	# docker gives the lines of a tty are no reliable order.
	method markConsole () {
		$consoleStart = scalar $self->_allConsoleLines;
		return;
	}

	# The console lines since the mark.
	method consoleLines () {
		my @lines = $self->_allConsoleLines;
		return @lines[ $consoleStart .. $#lines ];
	}

	# The console lines since the mark that match.
	method findInConsole ($pattern) {
		return grep { /$pattern/ } $self->consoleLines;
	}

	# The matching console lines since the mark once there is one, or none
	# after that many seconds.
	method waitForConsole ($pattern, $seconds) {
		my @found;
		waitFor($seconds, sub { @found = $self->findInConsole($pattern) });
		return @found;
	}

	# The server's console since the container's creation, from docker logs.
	method _allConsoleLines () {
		my ($output, $exit) = capture_merged { system('docker', 'logs', $container) };
		die "Server: docker logs $container failed: $output\n" unless $exit == 0;
		return split /\r?\n/, $output;
	}

	# Runs docker and returns its output.
	method _docker (@arguments) {
		my ($stdout, $stderr, $exit) = capture { system('docker', @arguments) };
		die "Server: docker @arguments failed: $stderr\n" unless $exit == 0;
		return $stdout;
	}

	# Calls the condition until it is true or the seconds have passed, and
	# returns its last result.
	sub waitFor ($seconds, $condition, $step = $POLL_SECONDS) {
		my $deadline = time + $seconds;
		while (1) {
			my $result = $condition->();
			return $result if $result || time >= $deadline;
			sleep($step);
		}
	}
}

1;

__END__

=head1 NAME

Etf2lSourceTV::Test::Server - The test server t/e2e.t drives

=head1 SYNOPSIS

	my $server = Etf2lSourceTV::Test::Server->new;
	$server->restart;
	$server->markConsole;
	$server->run('mp_restartgame 3');
	my ($line) = $server->waitForConsole(qr/Recording started: /, 30);
	Etf2lSourceTV::Test::Server::waitFor(20, sub { !$server->hasFile('/tmp/x') });

=head1 DESCRIPTION

Reads the configuration from the environment (see the POD of F<t/e2e.t>),
with the defaults of the local test server of F<server/compose.yaml>. The
server runs in a docker container: the console is its C<docker logs>, files
are reached with C<docker exec>, and C<restart> restarts the container and
waits until SourceTV broadcasts (180 seconds) and RCON answers (60 seconds),
dying otherwise.

=head1 METHODS

=head2 restart, reconnect, run, rcon

Restarts the container; connects RCON anew once it answers (30 seconds);
runs an RCON command and returns its output; the
L<Games::TF2::Server::Rcon> it runs on.

=head2 inContainer, hasFile, game, container

A command in the container and its exit code; whether a path exists
there; the game directory there; the container's name.

=head2 markConsole, consoleLines, findInConsole, waitForConsole

Marks where the console starts for the others; the lines since the mark;
those that match a pattern; those that match once there is one, or none
after the given seconds.

=head2 waitFor

A function: calls a condition every half second (or the given step) until
it is true or the seconds have passed, and returns its last result.

=cut
