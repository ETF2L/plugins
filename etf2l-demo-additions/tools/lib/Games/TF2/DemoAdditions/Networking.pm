# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

use Games::TF2::DemoAdditions::Item;

class Games::TF2::DemoAdditions::Networking {
	use Readonly;

	Readonly my $SAMPLES_TABLE   => 'networking/samples';
	Readonly my $SAMPLE_VERSION  => 1;
	Readonly my $SAMPLE_BYTES    => 70;
	Readonly my $FLAG_SDR        => 1 << 0;
	Readonly my $FLAG_TIMING_OUT => 1 << 1;
	Readonly my @FLOWS           => qw(latency avg_latency loss choke data packets);

	field $demo    :param :reader;
	field $samples :param :reader;
	field $unknownRecords :param(unknown_records) :reader;

	sub decode ($class, %args) {
		my ($records, $filter) = @args{qw(records filter)};
		my $unknown = 0;
		my @samples;
		foreach my $record (grep { $_->table eq $SAMPLES_TABLE } $records->@*) {
			my $sample = sampleOf($record);
			if (!defined $sample) {
				++$unknown;
				next;
			}
			push @samples, $sample if $filter->keeps($sample->tick, $sample->players);
		}
		return $class->new(demo => $args{demo}, samples => \@samples, unknown_records => {$SAMPLES_TABLE => $unknown});
	}

	# A sample, or undef for one of another version or size or without a
	# user id.
	sub sampleOf ($record) {
		my $data = $record->data;
		return undef unless defined $record->user && length $data == $SAMPLE_BYTES;
		my ($version, $flags, @values) = unpack 'C C (f< f<)6 V V V f< V', $data;
		return undef unless $version == $SAMPLE_VERSION;

		my %flows = map { $FLOWS[$_] => {in => $values[ 2 * $_ ], out => $values[ 2 * $_ + 1 ]} } 0 .. $#FLOWS;
		my ($dataRate, $cmdrate, $updaterate, $interp, $rate) = @values[ 2 * @FLOWS .. $#values ];
		return Games::TF2::DemoAdditions::Networking::Sample->new(
			tick       => $record->tick,
			time       => $record->time,
			player     => $record->player,
			sdr        => $flags & $FLAG_SDR        ? 1 : 0,
			timing_out => $flags & $FLAG_TIMING_OUT ? 1 : 0,
			%flows,
			data_rate  => $dataRate,
			cmdrate    => $cmdrate,
			updaterate => $updaterate,
			interp     => $interp,
			rate       => $rate,
		);
	}

	method TO_JSON () {
		return {demo => $demo, samples => $samples, unknown_records => $unknownRecords};
	}
}

class Games::TF2::DemoAdditions::Networking::Sample :does(Games::TF2::DemoAdditions::Item) {
	use Games::TF2::DemoAdditions::Values qw(bool float32);

	field $isSdr       :param(sdr);
	field $isTimingOut :param(timing_out);
	field $latency     :param :reader;
	field $avgLatency  :param(avg_latency) :reader;
	field $loss        :param :reader;
	field $choke       :param :reader;
	field $data        :param :reader;
	field $packets     :param :reader;
	field $dataRate    :param(data_rate) :reader;
	field $cmdrate     :param :reader;
	field $updaterate  :param :reader;
	field $interp      :param :reader;
	field $rate        :param :reader;

	method isSdr ()       { return $isSdr }
	method isTimingOut () { return $isTimingOut }

	sub flowJson ($flow) {
		return {in => float32($flow->{in}), out => float32($flow->{out})};
	}

	method TO_JSON () {
		return {
			$self->itemJson,
			sdr         => bool($isSdr),
			timing_out  => bool($isTimingOut),
			latency     => flowJson($latency),
			avg_latency => flowJson($avgLatency),
			loss        => flowJson($loss),
			choke       => flowJson($choke),
			data        => flowJson($data),
			packets     => flowJson($packets),
			data_rate   => $dataRate,
			cmdrate     => $cmdrate,
			updaterate  => $updaterate,
			interp      => float32($interp),
			rate        => $rate,
		};
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Networking - What etf2l-demo-additions-networking wrote into a demo

=head1 SYNOPSIS

	my $networking = Games::TF2::DemoAdditions->new(file => 'match.dem')->networking;
	say $_->tick, ' ', $_->latency->{out} foreach $networking->samples->@*;

=head1 DESCRIPTION

The players' network samples from the table C<networking/samples>, made by
L<Games::TF2::DemoAdditions/networking>.

=head1 METHODS

=head2 samples

Every sample kept, in the order of the demo. Each has C<tick>, C<time>,
C<player>, C<isSdr> (connected through Steam Datagram Relay),
C<isTimingOut>, the flows C<latency> (seconds, of the latest packet),
C<avgLatency> (seconds), C<loss> and C<choke> (shares from 0 to 1), C<data>
(bytes per second) and C<packets> (per second), each a hash of C<in> (what
the server receives) and C<out> (what it sends), and C<dataRate> (bytes per
second the server may send), C<cmdrate>, C<updaterate>, C<interp> and
C<rate> (the client's settings).

=head2 unknownRecords

C<{'networking/samples' =E<gt> n}>: samples that could not be read, of a
format version this module does not know, of the wrong size or without a
user id.

=head2 demo

The L<Games::TF2::DemoAdditions::Demo>.

=head2 TO_JSON

C<{demo, samples, unknown_records}>.

=cut
