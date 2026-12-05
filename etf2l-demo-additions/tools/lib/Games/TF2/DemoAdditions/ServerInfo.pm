# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Games::TF2::DemoAdditions::ServerInfo {
	use Readonly;

	Readonly my $SERVER_TABLE   => 'server-info/server';
	Readonly my $SERVER_VERSION => '1';
	Readonly my $VERSION_KEY    => '.version';

	field $demo       :param :reader;
	field $info       :param :reader;
	field $cvars      :param :reader;
	field $plugins    :param :reader;
	field $extensions :param :reader;
	field $changes    :param :reader;
	field $unknownRecords :param(unknown_records) :reader;

	# The table is stateful: the extension starts every demo with the last
	# record of each key, at tick 0, and an empty record removes its key.
	sub decode ($class, %args) {
		my @records = grep { $_->table eq $SERVER_TABLE } $args{records}->@*;
		my $isKnown = grep { $_->key eq $VERSION_KEY && $_->data eq $SERVER_VERSION } @records;
		my %start   = (info => {}, cvar => {}, plugin => {}, extension => {});
		my @changes;
		my $unknown = 0;
		foreach my $record (grep { $_->key ne $VERSION_KEY } @records) {
			my ($kind, $name, $value) = $isKnown ? entryOf($record) : ();
			if (!defined $kind) {
				++$unknown;
				next;
			}
			if ($record->tick > 0) {
				push @changes, Games::TF2::DemoAdditions::ServerInfo::Change->new(tick => $record->tick, time => $record->time, kind => $kind, name => $name, value => $value);
				next;
			}
			if (defined $value) {
				$start{$kind}{ $record->key } = [ $name, $value ];
				next;
			}
			delete $start{$kind}{ $record->key };
		}

		my %byName = map {
			my $kind = $_;
			$kind => {map { $_->[0] => $_->[1] } values $start{$kind}->%*}
		} keys %start;
		return $class->new(
			demo            => $args{demo},
			info            => $byName{info},
			cvars           => $byName{cvar},
			plugins         => $byName{plugin},
			extensions      => $byName{extension},
			changes         => \@changes,
			unknown_records => {$SERVER_TABLE => $unknown},
		);
	}

	# The kind, the name and the value of a record (undef for a removed
	# key); nothing for fields that do not fit the key.
	sub entryOf ($record) {
		my ($kind, $name) = $record->key =~ /\A(cvar|plugin|extension):(.+)\z/;
		($kind, $name) = ('info', $record->key) unless defined $kind;
		my @fields = $record->fields;
		return ($kind, $name, undef) unless @fields;

		if ($kind eq 'plugin') {
			return () unless @fields == 6;
			my ($file, $pluginName, $version, $author, $status, $sha256) = @fields;
			return ($kind, $file, Games::TF2::DemoAdditions::ServerInfo::Plugin->new(name => $pluginName, version => $version, author => $author, status => $status, sha256 => $sha256));
		}
		if ($kind eq 'extension') {
			return () unless @fields == 2;
			return ($kind, $name, Games::TF2::DemoAdditions::ServerInfo::Extension->new(file => $fields[0], sha256 => $fields[1]));
		}
		return () unless @fields == 1;
		return ($kind, $name, $fields[0]);
	}

	method TO_JSON () {
		return {demo => $demo, info => $info, cvars => $cvars, plugins => $plugins, extensions => $extensions, changes => $changes, unknown_records => $unknownRecords};
	}
}

class Games::TF2::DemoAdditions::ServerInfo::Plugin {
	field $name    :param :reader;
	field $version :param :reader;
	field $author  :param :reader;
	field $status  :param :reader;
	field $sha256  :param :reader;

	# An empty hash, of a server without the smcrypto extension, is left out.
	method TO_JSON () {
		my %hash = length $sha256 ? (sha256 => $sha256) : ();
		return {name => $name, version => $version, author => $author, status => $status, %hash};
	}
}

class Games::TF2::DemoAdditions::ServerInfo::Extension {
	field $file   :param :reader;
	field $sha256 :param :reader;

	method TO_JSON () {
		my %hash = length $sha256 ? (sha256 => $sha256) : ();
		return {file => $file, %hash};
	}
}

class Games::TF2::DemoAdditions::ServerInfo::Change {
	use Games::TF2::DemoAdditions::Values qw(bool);

	field $tick  :param :reader;
	field $time  :param :reader;
	field $kind  :param :reader;
	field $name  :param :reader;
	field $value :param :reader = undef;

	method isRemoved () { return !defined $value }

	method TO_JSON () {
		my %change = (tick => $tick, time => $time, kind => $kind, name => $name);
		return {%change, removed => bool(1)} unless defined $value;
		return {%change, value => $value} unless ref $value;
		return {%change, $kind => $value};
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::ServerInfo - What etf2l-demo-additions-server-info wrote into a demo

=head1 SYNOPSIS

	my $server = Games::TF2::DemoAdditions->new(file => 'match.dem')->server_info;
	say $server->info->{map}, ' with SourceMod ', $server->info->{sourcemod};
	say $_->tick, ' ', $_->kind, ' ', $_->name foreach $server->changes->@*;

=head1 DESCRIPTION

The server's map, tick rate and versions, its listed cvars, plugins and
extensions from the table C<server-info/server>, made by
L<Games::TF2::DemoAdditions/server_info>: as they were when the recording
started, and every change after that.

=head1 METHODS

=head2 info

The map, tick rate, host name, versions and the recording's Unix time, by
name, as the recording started.

=head2 cvars

The listed cvars by name (in lower case) with their values, as the
recording started.

=head2 plugins

The loaded plugins by file name, each a
C<Games::TF2::DemoAdditions::ServerInfo::Plugin> with C<name>, C<version>,
C<author>, C<status> (SourceMod's: C<running>, C<paused>, C<error>, ...) and
C<sha256> (empty without the smcrypto extension).

=head2 extensions

The running extensions by name (such as C<sdktools.ext>), each a
C<Games::TF2::DemoAdditions::ServerInfo::Extension> with C<file> (the path
of its library below the game directory) and C<sha256>.

=head2 changes

Everything written after the start, in the order of the demo, each a
C<Games::TF2::DemoAdditions::ServerInfo::Change> with C<tick>, C<time>,
C<kind> (C<cvar>, C<plugin>, C<extension> or C<info>), C<name> and
C<value>: the text of a cvar or info, a plugin or an extension as above,
undef when the key was removed (C<isRemoved>). A plugin's name is its file
name; a removed plugin's the table's key, in lower case.

=head2 unknownRecords

C<{'server-info/server' =E<gt> n}>: records that could not be read, of a
format version this module does not know or with fields that do not fit
their key.

=head2 demo

The L<Games::TF2::DemoAdditions::Demo>.

=head2 TO_JSON

C<{demo, info, cvars, plugins, extensions, changes, unknown_records}>; a
change is C<{tick, time, kind, name}> with C<value> for a cvar or info,
C<plugin> or C<extension> for those, and C<removed: true> for a removed key.

=cut
