# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Games::TF2::DemoAdditions::Record {
	use Encode ();
	use Games::TF2::DemoAdditions::Player;

	field $tick    :param :reader;
	field $time    :param :reader;
	field $table   :param :reader;
	field $key     :param :reader;
	field $data    :param :reader;
	field $players :param = {};

	# The key as the user id it is in the tables keyed by player.
	method user () {
		return $key =~ /\A[0-9]+\z/ ? 0 + $key : undef;
	}

	# The player of a user id as the userinfo table had them when the record
	# was written.
	method playerOf ($userId) {
		return $players->{$userId} // Games::TF2::DemoAdditions::Player->unknown($userId);
	}

	method player () {
		my $userId = $self->user;
		return defined $userId ? $self->playerOf($userId) : undef;
	}

	method isEmpty () { return $data eq '' }

	# The data as text; invalid UTF-8 is replaced.
	method text () {
		return Encode::decode('UTF-8', $data);
	}

	# The tab-separated fields of a text record, unescaped; none for an
	# empty record.
	method fields () {
		return () if $data eq '';
		return map { unescape($_) } split /\t/, $self->text, -1;
	}

	# Undoes the escapes of a text field: \t \n \r \\ ; a backslash before
	# anything else is kept as it is.
	sub unescape ($field) {
		my %unescaped = (t => "\t", n => "\n", r => "\r", '\\' => '\\');
		return $field =~ s/\\([tnr\\])/$unescaped{$1}/gr;
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Record - One record of the demoadddata extension

=head1 SYNOPSIS

	foreach my $record ($reader->records->@*) {
		say $record->tick, ' ', $record->table, ' ', $record->key;
	}

=head1 DESCRIPTION

One entry of one of the plugins' string tables as it changed in the demo:
the C<tick> of its frame (the demo tick), its C<time> in seconds from the
demo's start, the C<table>, the C<key> and the C<data> as bytes (empty when
the entry has none).

=head1 METHODS

=head2 tick, time, table, key, data

As above.

=head2 user

The key as a user id, undef for a key that is none.

=head2 player, playerOf

	my $player = $record->player;
	my $victim = $record->playerOf($victimId);

The L<Games::TF2::DemoAdditions::Player> of the record's user id or of the
given one, as the C<userinfo> table had them when the record was written.
C<player> is undef for a key that is no user id.

=head2 isEmpty

True when the record has no data.

=head2 text, fields

The data as text (invalid UTF-8 replaced), and the tab-separated fields of a
text record with C<\t>, C<\n>, C<\r> and C<\\> unescaped; no fields for an
empty record.

=cut
