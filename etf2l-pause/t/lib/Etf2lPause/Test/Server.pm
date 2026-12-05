# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lPause::Test::Server {
	use Capture::Tiny qw(capture);
	use File::Temp    qw(tempdir);
	use Readonly;
	use Time::HiRes qw(sleep time);

	use Games::TF2::Server::Rcon;

	use Etf2lPause::Test::Player;

	Readonly my $PREFIX            => 'ETF2L_PAUSE_E2E_';
	Readonly my $LOCAL_PORT        => 27015;
	Readonly my $LOCAL_PASSWORD    => 'tf2dev';
	Readonly my $LOCAL_CONTAINER   => 'tf2-etf2l-pause-test';
	Readonly my $SERVER_GAME       => '/home/tf2/server/tf';
	Readonly my $TABLES_DEMO       => 'etf2l-pause-e2e-tables';
	Readonly my $RECORD_SECONDS    => 1;
	Readonly my $POLL_SECONDS      => 0.05;
	Readonly my $FIRST_STEAM_ID    => 76561197960265729;
	Readonly my $FOREVER_MS        => 86400000;
	Readonly my $COUNTDOWN_SECONDS => 5;
	Readonly my $UNPAUSE_SECONDS   => 5;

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
		$container = $ENV{"${PREFIX}CONTAINER"} // $LOCAL_CONTAINER;
		$scratch   = tempdir(CLEANUP => 1);
		$tables    = $ENV{"${PREFIX}TABLES"} // $self->_recordTables;
		die "Server: no tables demo at $tables\n" unless -s $tables;
	}

	# Runs an RCON command and returns what the server printed.
	method run ($command) {
		return $rcon->run($command);
	}

	# What the test plugin's pause_probe prints: whether the game is paused,
	# whether it waits for players, the cloak meter of every spy and the
	# ubercharge of every medic by name.
	method probe () {
		my $output = $rcon->run('pause_probe');
		my ($paused, $waiting) = $output =~ /probe paused=(\d) tick=\d+ waiting=(\d)/;
		die "Server: pause_probe printed no state (is pause-probe loaded?): $output\n" unless defined $paused;
		my %cloak  = $output =~ /probe spy "([^"]*)" bot=\d cloak=([\d.]+)/g;
		my %charge = $output =~ /probe medic "([^"]*)" bot=\d charge=([\d.]+)/g;
		return {
			paused  => $paused == 1,
			waiting => $waiting == 1,
			cloak   => {map { $_ => 0 + $cloak{$_} } keys %cloak},
			charge  => {map { $_ => 0 + $charge{$_} } keys %charge},
		};
	}

	method isPaused () {
		return $self->probe->{paused};
	}

	# Leaves the game unpaused for the next check: the console's unpause,
	# without a countdown.
	method unpauseNow () {
		return unless $self->isPaused;
		$rcon->run('sm_etf2l_pause_countdown 0');
		$rcon->run('unpause');
		$self->waitUntil($UNPAUSE_SECONDS, sub { !$self->isPaused });
		$rcon->run("sm_etf2l_pause_countdown $COUNTDOWN_SECONDS");
		return;
	}

	# A player that connects; it is polled whenever the test waits.
	method connect ($name) {
		my $player = Etf2lPause::Test::Player->new(
			address  => $address,
			tables   => $tables,
			name     => $name,
			steam_id => '' . $nextSteamId++,
		);
		push @players, $player;
		return $player;
	}

	# Takes the player off the server cleanly at once.
	method leave ($player) {
		@players = grep { $_ != $player } @players;
		$player->disconnect->close;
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

	# Polls until the condition returns something true, for up to that many
	# seconds, checking it every step seconds; returns its last result.
	method waitUntil ($seconds, $condition, $step = $POLL_SECONDS) {
		my $deadline = time + $seconds;
		while (time < $deadline) {
			my $found = $condition->();
			return $found if $found;
			$self->pass($step);
		}
		return $condition->();
	}

	# A demo of this server build, for the players' send tables, recorded
	# with SourceTV and copied out of the server's container.
	method _recordTables () {
		$rcon->run('tv_stoprecord');
		my $reply = $rcon->run("tv_record $TABLES_DEMO");
		die "Server: tv_record did not start: $reply\n" unless $reply =~ /Recording SourceTV demo/;
		sleep($RECORD_SECONDS);
		$rcon->run('tv_stoprecord');
		my $path = "$scratch/$TABLES_DEMO.dem";
		$self->_docker('cp', "$container:$SERVER_GAME/$TABLES_DEMO.dem", $path);
		return $path;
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

Etf2lPause::Test::Server - The server the end-to-end test drives

=head1 SYNOPSIS

	my $server = Etf2lPause::Test::Server->new;
	my $player = $server->connect('e2e');
	$server->waitUntil( 30, sub { $player->inGame } ) or die;
	$player->command('pause');
	my $paused = $server->waitUntil( 10, sub { $server->isPaused } );
	$server->unpauseNow;
	$server->leaveAll;

=head1 DESCRIPTION

Reads the configuration from the environment (see the POD of F<t/e2e.t>),
with the defaults of the local test server of F<server/compose.yaml>. Without
a tables demo it records one with SourceTV and copies it out of the server's
container. It runs RCON commands, reads the game's state through the test
plugin's C<pause_probe>, and connects players, which it polls whenever the
test waits. Dies when the server or its container cannot be reached.

=head1 METHODS

=head2 run, rcon

An RCON command; the L<Games::TF2::Server::Rcon> it runs on, for its cvar
methods (C<cvar>, C<set_cvars>).

=head2 probe, isPaused, unpauseNow

What C<pause_probe> prints, as a hash: C<paused> and C<waiting> (for
players) as booleans, C<cloak> (every spy's cloak meter) and C<charge> (every
medic's ubercharge) as hashes by player name; whether the game is paused;
the console's unpause without a countdown, after which
C<sm_etf2l_pause_countdown> is 5 again.

=head2 connect, leave, leaveAll, abandon

Connects a L<Etf2lPause::Test::Player> without waiting for it; disconnects
players cleanly; lets a player fall silent for good without a disconnect,
as a killed client (the caller closes it).

=head2 pass, waitUntil

Lets time pass while polling the players; polls until a condition returns
something true or the seconds have passed, and returns its last result.

=cut
