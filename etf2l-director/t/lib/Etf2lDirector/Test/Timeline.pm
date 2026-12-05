# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Etf2lDirector::Test::Timeline {
	use JSON::MaybeXS qw(decode_json);

	field $file      :param;
	field $recording :reader;
	field @shots;
	field @facts;
	field @rigs;

	ADJUST {
		open(my $handle, '<', $file) or die "Timeline: cannot read $file: $!\n";
		my %lines = (shot => \@shots, fact => \@facts, rig => \@rigs);
		while (my $text = <$handle>) {
			next unless $text =~ /\S/;
			my $line = decode_json($text);
			$recording //= $line if $line->{type} eq 'recording';
			push $lines{$line->{type}}->@*, $line if $lines{$line->{type}};
		}
		close($handle);
		die "Timeline: $file has no recording line\n" unless $recording;
	}

	# The shots in the order of the log.
	method shots () {
		return @shots;
	}

	method facts () {
		return @facts;
	}

	# The rigs' poses in the order of the log.
	method rigs () {
		return @rigs;
	}
}

1;

__END__

=head1 NAME

Etf2lDirector::Test::Timeline - The director's timeline log of a recording

=head1 SYNOPSIS

	my $timeline = Etf2lDirector::Test::Timeline->new( file => 'e2e-director.timeline.jsonl' );
	say $timeline->recording->{tick};
	say $_->{broadcast_tick}, ' ', $_->{kind} foreach $timeline->shots;

=head1 DESCRIPTION

Reads the JSON lines of the timeline log the director writes next to a demo
and dies when it cannot be read or has no C<recording> line.

=head1 METHODS

=head2 recording

The first C<recording> line: the server tick the recording started at, its
C<tick_interval>, ...

=head2 shots, facts, rigs

The C<shot>, C<fact> and C<rig> lines in the order of the log, as hashes.

=cut
