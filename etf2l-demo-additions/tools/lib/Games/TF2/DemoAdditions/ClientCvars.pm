# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

use Games::TF2::DemoAdditions::Item;

class Games::TF2::DemoAdditions::ClientCvars {
	use Readonly;

	Readonly my $ANSWERS_TABLE   => 'client-cvars/answers';
	Readonly my $ANSWERS_VERSION => '1';
	Readonly my $VERSION_KEY     => '.version';
	Readonly my %IS_STATUS       => map { $_ => 1 } qw(ok notfound notvalid protected unanswered);

	field $demo  :param :reader;
	field $cvars :param :reader;
	field $unknownRecords :param(unknown_records) :reader;

	sub decode ($class, %args) {
		my ($records, $filter) = @args{qw(records filter)};
		my @records   = grep { $_->table eq $ANSWERS_TABLE } $records->@*;
		my $isKnown   = grep { $_->key eq $VERSION_KEY && $_->data eq $ANSWERS_VERSION } @records;
		my $unknown   = 0;
		my @answers;
		foreach my $record (grep { $_->key ne $VERSION_KEY } @records) {
			my $answer = $isKnown ? answerOf($record) : undef;
			if (!defined $answer) {
				++$unknown;
				next;
			}
			push @answers, $answer if $filter->keeps($answer->tick, $answer->players);
		}
		return $class->new(demo => $args{demo}, cvars => \@answers, unknown_records => {$ANSWERS_TABLE => $unknown});
	}

	# The cvar's name, the status and the value; undef for anything else or
	# a record without a user id.
	sub answerOf ($record) {
		return undef unless defined $record->user;
		my @fields = $record->fields;
		return undef unless @fields == 3;
		my ($cvar, $status, $value) = @fields;
		return undef unless length $cvar && $IS_STATUS{$status};
		return Games::TF2::DemoAdditions::ClientCvars::Answer->new(
			tick   => $record->tick,
			time   => $record->time,
			player => $record->player,
			cvar   => $cvar,
			status => $status,
			value  => $value,
		);
	}

	method TO_JSON () {
		return {demo => $demo, cvars => $cvars, unknown_records => $unknownRecords};
	}
}

class Games::TF2::DemoAdditions::ClientCvars::Answer :does(Games::TF2::DemoAdditions::Item) {
	field $cvar   :param :reader;
	field $status :param :reader;
	field $value  :param :reader;

	method TO_JSON () { return {$self->itemJson, cvar => $cvar, status => $status, value => $value} }
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::ClientCvars - What etf2l-demo-additions-client-cvars wrote into a demo

=head1 SYNOPSIS

	my $answers = Games::TF2::DemoAdditions->new(file => 'match.dem')->client_cvars;
	say $_->player->name // '?', ' ', $_->cvar, ' ', $_->status, ' ', $_->value foreach $answers->cvars->@*;

=head1 DESCRIPTION

What each player's client answered when the server asked it for a cvar,
from the table C<client-cvars/answers>, made by
L<Games::TF2::DemoAdditions/client_cvars>.

=head1 METHODS

=head2 cvars

Every answer kept, in the order of the demo: all known ones when the
recording started, then each one that differed from the last. Each has
C<tick>, C<time>, C<player>, C<cvar>, C<status> (C<ok>, C<notfound> for a
cvar the client lacks, C<notvalid> for a command, C<protected> for a cvar
the client may not tell, or C<unanswered>) and C<value> (empty unless the
status is C<ok>).

=head2 unknownRecords

C<{'client-cvars/answers' =E<gt> n}>: records that could not be read, of a
format version this module does not know, without a user id, or not three
fields with a known status.

=head2 demo

The L<Games::TF2::DemoAdditions::Demo>.

=head2 TO_JSON

C<{demo, cvars, unknown_records}>.

=cut
