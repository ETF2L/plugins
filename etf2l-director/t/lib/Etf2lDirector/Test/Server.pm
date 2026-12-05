# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lDirector::Test::Server {
	use Capture::Tiny qw(capture);
	use File::Temp    qw(tempdir);
	use Readonly;
	use Time::HiRes qw(sleep);

	use Games::TF2::Server::Rcon;

	Readonly my $PREFIX               => 'ETF2L_DIRECTOR_E2E_';
	Readonly my $LOCAL_PORT           => 27815;
	Readonly my $LOCAL_PASSWORD       => 'stvprobe';
	Readonly my $LOCAL_CONTAINER      => 'etf2l-director-test';
	Readonly my $SOURCETV_PORT_OFFSET => 5;
	Readonly my $SERVER_GAME          => '/home/tf2/server/tf';
	Readonly my $SERVER_LOGS          => "$SERVER_GAME/addons/sourcemod/logs";
	Readonly my $TABLES_DEMO          => 'e2e-director-tables';
	Readonly my $TABLES_SECONDS       => 3;
	Readonly my $STOP_SECONDS         => 2;

	field $rcon             :reader;
	field $spectatorAddress :reader;
	field $container;
	field $scratch;

	ADJUST {
		my $port = $ENV{"${PREFIX}PORT"} // $LOCAL_PORT;
		$rcon = Games::TF2::Server::Rcon->new(
			host     => $ENV{"${PREFIX}HOST"} // '127.0.0.1',
			port     => $port,
			password => $ENV{"${PREFIX}PASSWORD"} // $LOCAL_PASSWORD,
		);
		$spectatorAddress = ($ENV{"${PREFIX}ADDRESS"} // _localAddress()) . ':' . ($ENV{"${PREFIX}STV_PORT"} // $port + $SOURCETV_PORT_OFFSET);
		$container        = $ENV{"${PREFIX}CONTAINER"} // $LOCAL_CONTAINER;
		$scratch          = tempdir(CLEANUP => 1);
		$self->_docker('exec', $container, 'mkdir', '-p', "$SERVER_GAME/demos");
	}

	# Runs an RCON command and returns what the server printed.
	method run ($command) {
		return $rcon->run($command);
	}

	# A demo of this server build, for the spectator's send tables: the one
	# of the environment, else one recorded now.
	method tables () {
		return $ENV{"${PREFIX}TABLES"} if defined $ENV{"${PREFIX}TABLES"};
		$rcon->run('tv_stoprecord');
		$rcon->run("tv_record demos/$TABLES_DEMO");
		sleep($TABLES_SECONDS);
		$rcon->run('tv_stoprecord');
		sleep($STOP_SECONDS);
		return $self->fetch("demos/$TABLES_DEMO.dem");
	}

	# Removes a recording of an earlier run: demos/<name>.dem and its
	# timeline log.
	method removeRecording ($name) {
		$self->_docker('exec', $container, 'rm', '-f', "$SERVER_GAME/demos/$name.dem", "$SERVER_GAME/demos/$name.timeline.jsonl");
		return;
	}

	# Copies a file of the server, by its path below the game directory, into
	# the scratch directory and returns its path there.
	method fetch ($path) {
		my ($name) = $path =~ m{([^/]+)\z};
		my $local = "$scratch/$name";
		$self->_docker('cp', "$container:$SERVER_GAME/$path", $local);
		return $local;
	}

	# The shared ETF2L log of the server, where the director's debug lines
	# go.
	method etf2lLog () {
		return $self->_logs('etf2l_*.log');
	}

	# How many lines of SourceMod's error logs blame the director.
	method directorErrors () {
		return scalar grep { /etf2l-director\.smx/ } split /\n/, $self->_logs('errors_*.log');
	}

	# The logs of SourceMod's log directory that match the pattern, one after
	# the other; empty without any.
	method _logs ($pattern) {
		return $self->_docker('exec', $container, 'sh', '-c', "cat $SERVER_LOGS/$pattern 2>/dev/null || true");
	}

	# Runs docker and returns its output.
	method _docker (@arguments) {
		my ($stdout, $stderr, $exit) = capture { system('docker', @arguments) };
		die "Server: docker @arguments failed: $stderr\n" unless $exit == 0;
		return $stdout;
	}

	# The address SourceTV answers on: it ignores packets from loopback.
	sub _localAddress () {
		my ($stdout, $stderr, $exit) = capture { system('ip', '-4', '-o', 'addr', 'show', 'eth0') };
		my ($local) = $stdout =~ /inet (\d+\.\d+\.\d+\.\d+)/;
		die "Server: no IPv4 address of eth0 (set ${PREFIX}ADDRESS): $stderr\n" unless $exit == 0 && defined $local;
		return $local;
	}
}

1;

__END__

=head1 NAME

Etf2lDirector::Test::Server - The server the director's end-to-end test drives

=head1 SYNOPSIS

	my $server = Etf2lDirector::Test::Server->new;
	my $tables = $server->tables;
	$server->removeRecording('e2e-director');
	$server->run('tv_record demos/e2e-director');
	my $errors = $server->directorErrors;

=head1 DESCRIPTION

Reads the configuration from the environment (see the POD of F<t/e2e.t>),
with the defaults of the local test server of F<server/compose.yaml>. It runs
RCON commands and reads the server's files in its container with
C<docker exec> and C<docker cp>, locally as in CI. Dies when the server or its
container cannot be reached.

=head1 METHODS

=head2 run, rcon

An RCON command; the L<Games::TF2::Server::Rcon> it runs on, for its cvar
methods (C<cvar>, C<set_cvars>).

=head2 spectatorAddress

C<host:port> of SourceTV.

=head2 tables

The path of a demo of this server build: C<ETF2L_DIRECTOR_E2E_TABLES>, or
C<demos/e2e-director-tables.dem>, recorded for three seconds and copied out.

=head2 removeRecording, fetch

Removes C<demos/E<lt>nameE<gt>.dem> and its timeline log in the container;
copies a file, by its path below C<tf/>, into a scratch directory and returns
its path there.

=head2 etf2lLog, directorErrors

The text of the ETF2L logs (C<etf2l_*.log>); the number of lines of
SourceMod's error logs that name F<etf2l-director.smx>.

=cut
