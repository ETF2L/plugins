# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lSourceTV::Test::FakeDemosTf {
	use Encode         qw(decode);
	use File::Basename qw(basename);
	use IO::Socket::INET;
	use JSON::PP;
	use POSIX qw(_exit);
	use Readonly;

	Readonly my $HOST          => '127.0.0.1';
	Readonly my $LISTEN_QUEUE  => 5;
	Readonly my $HEADER_END    => "\r\n\r\n";
	Readonly my $DEFAULT_NAME  => 'demo.dem';
	Readonly my $READ_SIZE     => 65536;
	Readonly my $CHILD_SUCCESS => 0;
	Readonly my $CHILD_FAILURE => 1;

	field $port    :param;
	field $uploads :param;
	field $pid;

	# Binds the port before the fork, so that the server answers as soon as
	# new returns.
	ADJUST {
		die "FakeDemosTf: no uploads directory $uploads\n" unless -d $uploads;
		my $listener = IO::Socket::INET->new(
			LocalAddr => $HOST,
			LocalPort => $port,
			Listen    => $LISTEN_QUEUE,
			ReuseAddr => 1,
		) or die "FakeDemosTf: cannot listen on $HOST:$port: $@\n";
		$pid = fork // die "FakeDemosTf: cannot fork: $!\n";
		if ($pid == 0) {
			$self->_serve($listener);
			_exit($CHILD_SUCCESS);
		}
		close $listener;
	}

	# Kills the server and reaps it.
	method stop () {
		return unless defined $pid;
		kill 'TERM', $pid;
		waitpid $pid, 0;
		undef $pid;
		return;
	}

	# The stored upload of a demo by its file name, or undef.
	method storedUpload ($name) {
		opendir my $directory, $uploads or die "FakeDemosTf: cannot read $uploads: $!\n";
		my ($stored) = sort grep { /^\d+-\Q$name\E$/ } readdir $directory;
		closedir $directory;
		return defined $stored ? "$uploads/$stored" : undef;
	}

	# The child's loop: one request per connection, answered and closed.
	# Never returns to the test's code: an error ends the child.
	method _serve ($listener) {
		$SIG{__DIE__} = sub ($message) { print STDERR "FakeDemosTf: $message"; _exit($CHILD_FAILURE) };
		my $number = 0;
		while (my $client = $listener->accept) {
			my $answer = $self->_answer($client, \$number);
			print {$client} $answer;
			close $client;
		}
		_exit($CHILD_FAILURE);
	}

	method _answer ($client, $numberRef) {
		my ($requestLine, $headers, $body) = _readRequest($client);
		return _response(400, 'Bad request') unless defined $requestLine;
		return _response(404, 'Not found') unless $requestLine =~ m{^POST /upload[ ?]};
		my ($boundary) = ($headers->{'content-type'} // '') =~ /boundary="?([^";]+)"?/;
		return _response(400, 'No multipart form') unless defined $boundary;

		my %fields = _parseForm($body, $boundary);
		my $demo   = $fields{demo} // '';
		return _response(200, 'No demo uploaded') unless length $demo;

		my $number = ++$$numberRef;
		my %seen   = map { $_ => decode('UTF-8', $fields{$_} // '') } qw(name red blu key);
		my $stored = "$uploads/$number-" . (basename($seen{name}) || $DEFAULT_NAME);
		_writeFile($stored,        $demo);
		_writeFile("$stored.json", JSON::PP->new->canonical->utf8->encode({%seen, size => length $demo}));
		return _response(200, "STV available at: http://$HOST:$port/$number");
	}

	# The request line, the headers by lowercase name and the body of the
	# Content-Length; nothing for a request that breaks off.
	sub _readRequest ($client) {
		my $head = '';
		while (index($head, $HEADER_END) < 0) {
			return unless _readMore($client, \$head);
		}
		my ($headerText, $body) = split /\Q$HEADER_END\E/, $head, 2;
		my ($requestLine, @headerLines) = split /\r\n/, $headerText;
		my %headers = map { /^([^:]+):\s*(.*)$/ ? (lc $1 => $2) : () } @headerLines;
		my $length  = $headers{'content-length'} // 0;
		while (length $body < $length) {
			return unless _readMore($client, \$body);
		}
		return ($requestLine, \%headers, $body);
	}

	sub _readMore ($client, $bufferRef) {
		return sysread $client, $$bufferRef, $READ_SIZE, length $$bufferRef;
	}

	# The parts of a multipart form as name => content (bytes).
	sub _parseForm ($body, $boundary) {
		my %fields;
		foreach my $part (split /\r\n--\Q$boundary\E/, "\r\n$body") {
			my ($partHead, $content) = split /\Q$HEADER_END\E/, $part, 2;
			next unless defined $content;
			my ($name) = $partHead =~ /Content-Disposition:[^\r\n]*\bname="([^"]*)"/i;
			next unless defined $name;
			$fields{$name} = $content;
		}
		return %fields;
	}

	sub _writeFile ($path, $bytes) {
		open my $file, '>:raw', $path or die "FakeDemosTf: cannot write $path: $!\n";
		print {$file} $bytes;
		close $file or die "FakeDemosTf: cannot write $path: $!\n";
		return;
	}

	sub _response ($status, $text) {
		return "HTTP/1.0 $status\r\nContent-Type: text/plain\r\nContent-Length: " . length($text) . "\r\nConnection: close$HEADER_END$text";
	}
}

1;

__END__

=head1 NAME

Etf2lSourceTV::Test::FakeDemosTf - A stand-in for demos.tf's upload endpoint

=head1 SYNOPSIS

	my $demosTf = Etf2lSourceTV::Test::FakeDemosTf->new( port => 27223, uploads => $directory );
	defer { $demosTf->stop }
	my $path = $demosTf->storedUpload('match-20261204-042857-cp_badlands.dem');

=head1 DESCRIPTION

Forks a plain HTTP server on 127.0.0.1 at the given port, so the plugin
never puts the test's demos on the real site. It answers

	POST /upload   multipart form with demo (file), name, red, blu and key

like demos.tf, in plain text: C<STV available at: http://127.0.0.1:E<lt>portE<gt>/E<lt>nE<gt>>
for any key, C<No demo uploaded> for a form without a demo, 404 for any
other path. Every received demo is saved to the uploads directory as
C<E<lt>nE<gt>-E<lt>nameE<gt>>, next to C<E<lt>nE<gt>-E<lt>nameE<gt>.json> with the form's other
fields and the demo's size. Core Perl only.

C<new> dies when the port is taken; C<stop> kills the server and reaps it.
C<storedUpload> gives the path of the stored demo of a file name, or undef.

=cut
