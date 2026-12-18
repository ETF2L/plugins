#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;

use Cwd            qw(abs_path);
use Encode         qw(decode);
use File::Basename qw(dirname basename);
use File::Spec;
use Feature::Compat::Try;
use Getopt::Pad;
use List::Util qw(max min sum0 uniq first);
use Readonly;

our $VERSION = '0.01';

Readonly my $DEFAULT_TF2_DIR => '/mnt/u/Games/Steam/steamapps/common/Team Fortress 2';
Readonly my $MEDAL_PREFAB    => 'tournament_medal';
Readonly my $TABLE_FORMAT    => 3;

# The prefabs of paint cans: the plain paints and the team paints.
Readonly my %PAINT_PREFABS => map { $_ => 1 } qw(paint_can paint_can_team_color);

# The competition of a medal that names its league and a division only ("AsiaFortress Invite Participant").
Readonly my $LEAGUE_ITSELF => 'League';

# SourceMod's language codes and the TF2 resource files with the game's texts in that language.
Readonly my %RESOURCE_OF_LANGUAGE => (
	en   => 'english',
	de   => 'german',
	pl   => 'polish',
	es   => 'spanish',
	fr   => 'french',
	pt_p => 'portuguese',
	sv   => 'swedish',
	it   => 'italian',
	ru   => 'russian',
	fi   => 'finnish',
);

# TF2's class names in model file names, in the order of the class menu.
Readonly my @CLASSES => qw(scout soldier pyro demo heavy engineer medic sniper spy);

# Per-class model keys of items_game.txt name the demoman "demoman", its model files say "demo".
Readonly my %CLASS_OF_ITEM_KEY => (map { $_ => $_ } @CLASSES),
  demoman                      => 'demo';

# The model file formats the script reads (public/studio.h, version 48).
Readonly my $MDL_VERSION         => 48;
Readonly my $BONE_SIZE           => 216;
Readonly my $ANIMDESC_SIZE       => 100;
Readonly my $TEXTURE_SIZE        => 64;
Readonly my $BODYPART_SIZE       => 16;
Readonly my $VVD_VERTEX_SIZE     => 48;
Readonly my $ANIM_RAWPOS         => 0x01;
Readonly my $ANIM_RAWROT         => 0x02;
Readonly my $ANIM_ANIMPOS        => 0x04;
Readonly my $ANIM_ANIMROT        => 0x08;
Readonly my $ANIM_DELTA          => 0x10;
Readonly my $ANIM_RAWROT2        => 0x20;
Readonly my $STUDIO_DELTA_FLAG   => 0x0004;
Readonly my $VPK_SIGNATURE       => 0x55aa1234;
Readonly my $VPK_IN_DIRECTORY    => 0x7fff;
Readonly my $BACK_NORMAL_COSINE  => 0.97;
Readonly my $SYMMETRY_SEARCH_DEG => 12;
Readonly my $MENU_LINE_BYTES     => 60;
Readonly my $LOOK_KEY_BYTES      => 63;    # the plugin's LOOK_KEY_LENGTH less its terminator
Readonly my $PI                  => 4 * atan2(1, 1);

# Words that name what a medal was awarded for, not the event: an event's name ends before the first of them.
Readonly my $AWARD_WORDS => qr/\b(?:
	1st | 2nd | 3rd | 4th | First | Second | Third | Fourth | Gold | Golden | Silver | Bronze | Iron | Platinum | Steel
	| Participants? | Participation | Participante | Winners? | Champions? | Runner[- ]?[Uu]ps? | Finalists? | Helpers?
	| Staff | Supporters? | Donors? | Donators? | Contributors? | Playoffs? | Medal | Attendee | Spectator | Volunteer
	| Founder | Tier | Top \s* \d+ | Backer | Benefactor | Primeiro | Segundo | Terceiro
)\b/xi;

# Words that name a division of a competition: an event's name ends before them too.
Readonly my $DIVISION_WORDS => qr/\b(?:
	Open | Access | Central | Elite | Intermediate | Premier | Premiership | Main | Invite | Division | Div\d*
	| Beginner | Experienced | Amateur | Advanced | Newcomer | Professional
)\b/xi;

# The order of the languages in the table: the order of the plugins' phrases files.
Readonly my %RESOURCE_ORDER => do {
	my $index = 0;
	map { $_ => $index++ } qw(en de pl es fr pt_p sv it ru fi);
};

main() unless caller;

sub main() {
	my $toolDir = dirname(abs_path(__FILE__));
	my $opt     = GetOptions(
		description => 'Writes the medal table of etf2l-branding: the names of the paint cans in ten languages and, '
		  . 'for every look of every tournament medal in TF2\'s item list, the model to spawn, its menu categories and styles, and the rotation, centre and height '
		  . 'that stand it upright. It reads the item list, the models and materials and the English names '
		  . 'from a TF2 install. Run it after TF2 updates that add medals and review the diff of the table.',
		options => {
			'tf2|t' => {
				type    => 'dir',
				default => $DEFAULT_TF2_DIR,
				help    => 'TF2 install directory (the one with tf/ in it)',
			},
			'output|o' => {
				type    => 'string',
				default => File::Spec->catfile(dirname($toolDir), 'configs', 'etf2l-branding-medals.cfg'),
				help    => 'Table to write',
			},
			'rules|r' => {
				type    => 'file',
				default => File::Spec->catfile($toolDir, 'medal-rules.txt'),
				help    => 'Category rules: leagues, competitions and entry labels',
			},
		},
		examples => [ {text => 'Write the table from the local TF2 client', args => ''}, {text => 'Read another install, write somewhere else', args => '--tf2 ~/tf2 --output /tmp/medals.cfg'}, ],
	);

	my $game    = openGame($opt->tf2);
	my $rules   = readRules($opt->rules);
	my $catalog = buildCatalog($game, $rules);
	writeFile($opt->output, renderTable($catalog));
	binmode STDOUT, ':encoding(UTF-8)';
	print renderSummary($catalog, $opt->output);
	return;
}

# --- Game files ------------------------------------------------------------------------------------------------

# The parts of a TF2 install the table is computed from.
sub openGame($tf2Dir) {
	my $tfDir = File::Spec->catdir($tf2Dir, 'tf');
	die "$tf2Dir has no tf/ directory\n" unless -d $tfDir;
	my @vpks = map { openVpk(File::Spec->catfile($tfDir, $_)) } qw(tf2_misc_dir.vpk tf2_textures_dir.vpk);
	return {
		tfDir            => $tfDir,
		vpks             => \@vpks,
		build            => readBuild(File::Spec->catfile($tfDir, 'steam.inf')),
		tokensByLanguage => {map { $_ => readLocalization(File::Spec->catfile($tfDir, 'resource', "tf_$RESOURCE_OF_LANGUAGE{$_}.txt")) } keys %RESOURCE_OF_LANGUAGE},
		itemsKv          => parseKeyValues(decode('UTF-8', readFile(File::Spec->catfile($tfDir, 'scripts', 'items', 'items_game.txt')))),
		skeletons        => {map { $_ => playerSkeleton(\@vpks, $_) } @CLASSES},
	};
}

# The bones of a class's player model in its reference pose, which worn items copy by name (bone merging).
sub playerSkeleton($vpks, $class) {
	my $path       = "models/player/$class.mdl";
	my $data       = gameFile({vpks => $vpks}, $path) // die "The game has no $path\n";
	my $skeleton   = parseSkeleton($path, $data, headerFields($data));
	my $transforms = boneTransforms($skeleton);
	return {map { $skeleton->{bones}[$_]{name} => $transforms->[$_] } 0 .. $transforms->$#*};
}

sub readFile($path) {
	open my $fh, '<:raw', $path or die "Cannot read $path: $!\n";
	local $/;
	my $content = <$fh>;
	close $fh;
	return $content // '';
}

sub writeFile($path, $content) {
	open my $fh, '>:raw', $path or die "Cannot write $path: $!\n";
	print {$fh} $content;
	close $fh or die "Cannot write $path: $!\n";
	return;
}

sub readBuild($path) {
	my ($build) = readFile($path) =~ /^PatchVersion=(\d+)/m;
	die "$path names no PatchVersion\n" unless defined $build;
	return $build;
}

# A file of the game's VPKs, or undef when none has it.
sub gameFile($game, $path) {
	my $key = lc($path =~ tr{\\}{/}r);
	$key =~ s{/+}{/}g;
	foreach my $vpk ($game->{vpks}->@*) {
		my $entry = $vpk->{entries}{$key};
		return readVpkEntry($vpk, $entry) if $entry;
	}
	return;
}

# --- VPK -------------------------------------------------------------------------------------------------------

# The directory of a VPK (version 1 or 2): every file's archive, offset, length and preload bytes.
sub openVpk($dirPath) {
	my $data = readFile($dirPath);
	my ($signature, $version, $treeSize) = unpack 'L<L<L<', $data;
	die "$dirPath is no VPK\n"                                        unless $signature == $VPK_SIGNATURE;
	die "$dirPath has VPK version $version, only 1 and 2 are known\n" unless $version == 1 || $version == 2;
	my $headerSize = $version == 1 ? 12 : 28;
	my $position   = $headerSize;
	my $readString = sub() {
		my $end    = index $data, "\0", $position;
		my $string = substr $data, $position, $end - $position;
		$position = $end + 1;
		return $string;
	};
	my %entries;
	while (length(my $extension = $readString->())) {
		while (length(my $folder = $readString->())) {
			while (length(my $name = $readString->())) {
				my (undef, $preloadSize, $archive, $offset, $length) = unpack "x$position L< S< S< L< L<", $data;
				my $preload = substr $data, $position + 18, $preloadSize;
				$position += 18 + $preloadSize;
				my $path = ($folder eq ' ' ? '' : "$folder/") . "$name.$extension";
				$entries{lc $path} = {archive => $archive, offset => $offset, length => $length, preload => $preload};
			}
		}
	}
	return {path => $dirPath, dataStart => $headerSize + $treeSize, entries => \%entries};
}

sub readVpkEntry($vpk, $entry) {
	return $entry->{preload} unless $entry->{length};
	my $inDirectory = $entry->{archive} == $VPK_IN_DIRECTORY;
	my $archivePath = $inDirectory ? $vpk->{path} : $vpk->{path} =~ s/_dir\.vpk\z/sprintf('_%03d.vpk', $entry->{archive})/er;
	open my $handle, '<:raw', $archivePath or die "Cannot read $archivePath: $!\n";
	seek $handle, $entry->{offset} + ($inDirectory ? $vpk->{dataStart} : 0), 0 or die "Cannot seek in $archivePath: $!\n";
	my $read = read $handle, my $content, $entry->{length};
	close $handle;
	die "$archivePath ends inside a file\n" unless defined $read && $read == $entry->{length};
	return $entry->{preload} . $content;
}

# --- KeyValues -------------------------------------------------------------------------------------------------

# Parses KeyValues text into nested lists of [key, value] pairs (keys may repeat); values are strings or lists.
# Conditions like [$WIN32] are dropped.
sub parseKeyValues($text, %options) {
	my @stack = ([]);
	my $key;
	while (
		$text =~ m{\G(?:
			\s+
			| //[^\n]*
			| (?<open>\{)
			| (?<close>\})
			| "(?<quoted>(?:[^"\\]|\\.)*)"
			| (?<condition>\[[^\]\n]*\])
			| (?<bare>[^\s{}"]+)
		)}gcx
	  )
	{
		if (defined $+{open}) {
			die "KeyValues block without a key near offset " . pos($text) . "\n" unless defined $key;
			my $node = [];
			push $stack[-1]->@*, [ $key, $node ];
			push @stack,         $node;
			undef $key;
		}
		elsif (defined $+{close}) {
			die "Unbalanced } near offset " . pos($text) . "\n" if @stack == 1;
			pop @stack;
			undef $key;
		}
		elsif (defined $+{quoted} || defined $+{bare}) {
			my $token = $+{quoted} // $+{bare};
			$token = unescapeKeyValue($token) if $options{escapes} && defined $+{quoted};
			if (defined $key) {
				push $stack[-1]->@*, [ $key, $token ];
				undef $key;
			}
			else {
				$key = $token;
			}
		}
	}
	die "KeyValues text ends inside a block\n"                                             if @stack > 1;
	die "KeyValues text has unreadable characters near offset " . (pos($text) // 0) . "\n" if (pos($text) // 0) < length $text;
	return $stack[0];
}

sub unescapeKeyValue($text) {
	my %escaped = (n => "\n", t => "\t", '"' => '"', '\\' => '\\');
	return $text =~ s{\\(.)}{$escaped{$1} // $1}ger;
}

# The first value of a key (case-insensitive), or undef.
sub kvGet($node, $key) {
	my $pair = ref $node eq 'ARRAY' ? first { lc $_->[0] eq lc $key } $node->@* : undef;
	return $pair ? $pair->[1] : undef;
}

sub kvPath($node, @keys) {
	$node = kvGet($node, $_) foreach @keys;
	return $node;
}

# $over laid over $base: blocks of the same key are merged, values replaced.
sub kvMerge($base, $over) {
	my %overByKey;
	$overByKey{lc $_->[0]} //= $_ foreach $over->@*;
	my @merged;
	my %seen;
	foreach my $pair ($base->@*) {
		my $key = lc $pair->[0];
		next if $seen{$key}++;
		my $replacement = $overByKey{$key};
		if (!$replacement) {
			push @merged, $pair;
		}
		elsif (ref $pair->[1] && ref $replacement->[1]) {
			push @merged, [ $pair->[0], kvMerge($pair->[1], $replacement->[1]) ];
		}
		else {
			push @merged, $replacement;
		}
	}
	push @merged, grep { !$seen{lc $_->[0]}++ } $over->@*;
	return \@merged;
}

# The texts of the game's #tokens in one language, keyed by lower case token.
sub readLocalization($path) {
	my $raw  = readFile($path);
	my $text = decode('UTF-16LE', $raw =~ s/\A\xff\xfe//r);
	my $root = parseKeyValues($text, escapes => 1);
	my $list = kvPath($root, 'lang', 'Tokens') or die "$path has no lang/Tokens block\n";
	my %tokens;
	$tokens{lc $_->[0]} //= $_->[1] foreach grep { !ref $_->[1] } $list->@*;
	return \%tokens;
}

sub localize($game, $text) {
	return defined $text && $text =~ /\A#(.+)\z/ ? $game->{tokensByLanguage}{en}{lc $1} : $text;
}

# --- Medal items -----------------------------------------------------------------------------------------------

# Every tournament medal of the item list (an item whose prefabs include tournament_medal), with its prefabs laid
# under it: defindex, name, English description and the models it shows (one per style).
sub medalItems($game) {
	my $root    = kvGet($game->{itemsKv}, 'items_game') or die "items_game.txt has no items_game block\n";
	my %prefabs = map { lc $_->[0] => $_->[1] } (kvGet($root, 'prefabs') // [])->@*;
	my @items;
	foreach my $pair ((kvGet($root, 'items') // die "items_game.txt has no items block\n")->@*) {
		my ($defindex, $item) = $pair->@*;
		next unless $defindex =~ /\A\d+\z/ && ref $item;
		my @prefabNames = prefabChain($item, \%prefabs);
		next unless grep { $_ eq $MEDAL_PREFAB } @prefabNames;
		my $resolved = resolvePrefabs($item, \%prefabs, {});
		push @items, parseMedalItem($game, $defindex, $resolved);
	}
	return \@items;
}

# The paint cans of the item list (items whose prefabs include paint_can or paint_can_team_color): item number => language code => name,
# a language left out when its resource file lacks the name.
sub paintNames($game) {
	my $root    = kvGet($game->{itemsKv}, 'items_game');
	my %prefabs = map { lc $_->[0] => $_->[1] } (kvGet($root, 'prefabs') // [])->@*;
	my %names;
	foreach my $pair (kvGet($root, 'items')->@*) {
		my ($defindex, $item) = $pair->@*;
		next unless $defindex =~ /\A\d+\z/ && ref $item && grep { $PAINT_PREFABS{$_} } prefabChain($item, \%prefabs);
		my $token = kvGet(resolvePrefabs($item, \%prefabs, {}), 'item_name') // die "Paint can $defindex has no item_name\n";
		die "Paint can $defindex names no #token: $token\n" unless $token =~ /\A#(.+)\z/;
		my $key = lc $1;
		$names{$defindex} = {map { my $name = $game->{tokensByLanguage}{$_}{$key}; defined $name ? ($_ => $name =~ s/"/'/gr) : () } keys %RESOURCE_OF_LANGUAGE};
		die "Paint can $defindex has no English name\n" unless defined $names{$defindex}{en};
	}
	return \%names;
}

# The names of all prefabs an item builds on, its prefabs' prefabs included.
sub prefabChain($node, $prefabs, $depth = 0) {
	die "Prefabs nest deeper than 16 levels\n" if $depth > 16;
	my @names = split ' ', lc(kvGet($node, 'prefab') // '');
	return map { ($_, prefabChain($prefabs->{$_} // die("Unknown prefab $_\n"), $prefabs, $depth + 1)) } @names;
}

sub resolvePrefabs($node, $prefabs, $seen) {
	my $merged = [];
	foreach my $name (split ' ', lc(kvGet($node, 'prefab') // '')) {
		die "Prefab $name includes itself\n" if $seen->{$name};
		my $prefab = $prefabs->{$name} // die "Unknown prefab $name\n";
		$merged = kvMerge($merged, resolvePrefabs($prefab, $prefabs, {$seen->%*, $name => 1}));
	}
	return kvMerge($merged, $node);
}

# A medal item: its texts and the looks it shows. An item with styles shows one look per style; a style either
# picks a skin of the item's model or brings its own model.
sub parseMedalItem($game, $defindex, $item) {
	my $name    = kvGet($item, 'name') // die "Item $defindex has no name\n";
	my $model   = itemModel($item);
	my $visuals = kvGet($item,    'visuals');
	my $styles  = kvGet($visuals, 'styles');
	my @shows;
	if (ref $styles && $styles->@*) {
		foreach my $pair (sort { $a->[0] <=> $b->[0] } grep { $_->[0] =~ /\A\d+\z/ } $styles->@*) {
			my ($index, $style) = $pair->@*;
			my $styleModel = itemModel($style) // $model;
			next unless $styleModel;
			push @shows,
			  {
				model      => $styleModel,
				skin       => kvGet($style, 'skin') // kvGet($visuals, 'skin'),
				styleIndex => $index,
				styleName  => localize($game, kvGet($style, 'name')),
				ownModel   => defined itemModel($style),
			  };
		}
	}
	elsif ($model) {
		push @shows, {model => $model, skin => kvGet($visuals, 'skin')};
	}
	return {
		defindex    => $defindex,
		name        => $name,
		description => localize($game, kvGet($item, 'item_description')),
		shows       => \@shows,
	};
}

# The model set of an item or style: one model, or one per class. Each model names the class whose skeleton it is
# worn on; a single model is worn by every class and taken as the class its file name ends in, else the scout.
sub itemModel($node) {
	my $single = kvGet($node, 'model_player');
	return {models => [ {path => $single, class => classOfPath($single) // $CLASSES[0]} ]} if defined $single && length $single;
	my $perClass = kvGet($node, 'model_player_per_class');
	return $perClass unless ref $perClass;
	my $basename = kvGet($perClass, 'basename');
	return {models => [ map { {path => $basename =~ s/%s/$_/r, class => $_} } @CLASSES ], perClass => 1} if defined $basename;
	my %byClass = map { ($CLASS_OF_ITEM_KEY{lc $_->[0]} // die("Unknown class $_->[0] in model_player_per_class\n")) => $_->[1] }
	  grep { !ref $_->[1] } $perClass->@*;
	return {models => [ map { {path => $byClass{$_}, class => $_} } grep { $byClass{$_} } @CLASSES ], perClass => 1};
}

sub classOfPath($path) {
	my $classes = join '|', @CLASSES;
	my ($class) = lc(basename($path, '.mdl')) =~ /_($classes)\z/;
	return $class;
}

# --- Looks -----------------------------------------------------------------------------------------------------

# The items' shows gathered per look: a look is a model set, keyed by its file name without folder, extension and
# (for per-class sets) class suffix.
sub collectLooks($items) {
	my %looks;
	foreach my $item ($items->@*) {
		foreach my $show ($item->{shows}->@*) {
			my $model = $show->{model};
			my $key   = lookKey($model);
			my $look  = $looks{$key} //= {key => $key, models => $model->{models}, shows => []};
			die "Look $key names two model sets: $look->{models}[0]{path} and $model->{models}[0]{path}\n"
			  unless modelSetName($look->{models}) eq modelSetName($model->{models});
			push $look->{shows}->@*, {$show->%*, item => $item};
		}
	}
	return \%looks;
}

sub lookKey($model) {
	my $file    = lc basename($model->{models}[0]{path}, '.mdl');
	my $classes = join '|', @CLASSES;
	my $key     = $model->{perClass} ? $file =~ s/_(?:$classes)\z//r : $file;
	die "Look $key is longer than $LOOK_KEY_BYTES bytes, the plugin's limit (LOOK_KEY_LENGTH in catalog.inc)\n"
	  if length(Encode::encode('UTF-8', $key)) > $LOOK_KEY_BYTES;
	return $key;
}

sub modelSetName($models) {
	return join "\n", map { lc $_->{path} } $models->@*;
}

# --- Models ----------------------------------------------------------------------------------------------------

# The parts of an MDL (version 48) the table needs: bones, the first frame of its first sequence, materials, skin
# families and the vertex ranges of the default body.
sub parseModel($path, $data) {
	die "$path is too short for a model header\n" if length $data < 344;
	my ($id, $version) = unpack 'a4 l<', $data;
	die "$path is no studio model\n"                                     unless $id eq 'IDST';
	die "$path has model version $version, only $MDL_VERSION is known\n" unless $version == $MDL_VERSION;
	my $header = headerFields($data);
	die "$path includes other models; their animations are not read\n" if $header->{numincludemodels};
	return {
		parseSkeleton($path, $data, $header)->%*,
		materials    => modelMaterials($data, $header),
		skinFamilies => skinFamilies($data, $header),
		bodyRanges   => defaultBodyRanges($data, $header),
	};
}

# A model's bones and their pose in the first frame of its first sequence.
sub parseSkeleton($path, $data, $header) {
	my $bones = [ map { parseBone($data, $header->{boneindex} + $_ * $BONE_SIZE) } 0 .. $header->{numbones} - 1 ];
	die "$path has no bones\n" unless $bones->@*;
	return {path => $path, bones => $bones, pose => firstFramePose($path, $data, $header, $bones)};
}

sub headerFields($data) {
	my @names = qw(
	  flags numbones boneindex numbonecontrollers bonecontrollerindex numhitboxsets hitboxsetindex numlocalanim
	  localanimindex numlocalseq localseqindex activitylistversion eventsindexed numtextures textureindex
	  numcdtextures cdtextureindex numskinref numskinfamilies skinindex numbodyparts bodypartindex
	);
	my %header;
	@header{@names}           = unpack 'x152 l<' . scalar(@names), $data;
	$header{numincludemodels} = unpack 'x336 l<', $data;
	return \%header;
}

sub parseBone($data, $offset) {
	my @fields = unpack "x$offset l< l< x24 f<3 f<4 f<3 f<3 f<3 f<12", $data;
	my ($nameIndex, $parent) = splice @fields, 0, 2;
	my $poseToBone = [ @fields[ 16 .. 27 ] ];
	return {
		name       => cString($data, $offset + $nameIndex),
		parent     => $parent,
		pos        => [ @fields[ 0 .. 2 ] ],
		quat       => [ @fields[ 3 .. 6 ] ],
		rot        => [ @fields[ 7 .. 9 ] ],
		posScale   => [ @fields[ 10 .. 12 ] ],
		rotScale   => [ @fields[ 13 .. 15 ] ],
		poseToBone => [ [ $poseToBone->@[ 0 .. 3 ] ], [ $poseToBone->@[ 4 .. 7 ] ], [ $poseToBone->@[ 8 .. 11 ] ] ],
	};
}

sub cString($data, $offset) {
	my $end = index $data, "\0", $offset;
	die "Unterminated string at offset $offset\n" if $end < 0;
	return substr $data, $offset, $end - $offset;
}

# Every bone's position and rotation (relative to its parent) in frame 0 of the first animation of sequence 0, the
# pose a prop_dynamic shows: bones the animation leaves out (or weighs 0) keep their default.
sub firstFramePose($path, $data, $header, $bones) {
	my @pose = map { {pos => [ $_->{pos}->@* ], quat => [ $_->{quat}->@* ]} } $bones->@*;
	return \@pose unless $header->{numlocalseq} && $header->{numlocalanim};
	my $sequence      = $header->{localseqindex};
	my ($animIndexes) = unpack "x@{[$sequence + 60]} l<",           $data;
	my ($weightIndex) = unpack "x@{[$sequence + 156]} l<",          $data;
	my ($animNumber)  = unpack "x@{[$sequence + $animIndexes]} s<", $data;
	my $desc          = $header->{localanimindex} + $animNumber * $ANIMDESC_SIZE;
	my ($animFlags)   = unpack "x@{[$desc + 12]} l<", $data;
	my ($animBlock,    $animIndex)   = unpack "x@{[$desc + 52]} l< l<", $data;
	my ($sectionIndex, $sectionSize) = unpack "x@{[$desc + 80]} l< l<", $data;
	($animBlock, $animIndex) = unpack "x@{[$desc + $sectionIndex]} l< l<", $data if $sectionSize;
	die "$path keeps its animation in an external file\n" if $animBlock;
	my $isDelta = $animFlags & $STUDIO_DELTA_FLAG;
	@pose = map { {pos => [ 0, 0, 0 ], quat => [ 0, 0, 0, 1 ]} } $bones->@* if $isDelta;
	return \@pose unless $animIndex;

	my $anim = $desc + $animIndex;
	while (1) {
		my ($bone, $flags, $next) = unpack "x$anim C C s<", $data;
		die "$path animates bone $bone, it has " . scalar($bones->@*) . "\n" if $bone >= $bones->@*;
		my ($weight) = unpack "x@{[$sequence + $weightIndex + 4 * $bone]} f<", $data;
		if ($weight > 0) {
			$pose[$bone]{quat} = animQuaternion($data, $anim, $flags, $bones->[$bone]);
			$pose[$bone]{pos}  = animPosition($data, $anim, $flags, $bones->[$bone]);
		}
		last unless $next;
		$anim += $next;
	}
	return \@pose;
}

# CalcBoneQuaternion of public/bone_setup.cpp for frame 0.
sub animQuaternion($data, $anim, $flags, $bone) {
	my $values = $anim + 4;
	return quaternion48(unpack "x$values S< S< S<", $data) if $flags & $ANIM_RAWROT;
	return quaternion64(unpack "x$values Q<", $data)       if $flags & $ANIM_RAWROT2;
	unless ($flags & $ANIM_ANIMROT) {
		return $flags & $ANIM_DELTA ? [ 0, 0, 0, 1 ] : [ $bone->{quat}->@* ];
	}
	my @angle = map { animValue($data, $values, $_, $bone->{rotScale}[$_]) } 0 .. 2;
	@angle = map { $angle[$_] + $bone->{rot}[$_] } 0 .. 2 unless $flags & $ANIM_DELTA;
	return radianEulerQuaternion(@angle);
}

# CalcBonePosition of public/bone_setup.cpp for frame 0.
sub animPosition($data, $anim, $flags, $bone) {
	my $values = $anim + 4;
	if ($flags & $ANIM_RAWPOS) {
		my $offset = $values + ($flags & $ANIM_RAWROT ? 6 : 0) + ($flags & $ANIM_RAWROT2 ? 8 : 0);
		return [ map { halfFloat($_) } unpack "x$offset S< S< S<", $data ];
	}
	unless ($flags & $ANIM_ANIMPOS) {
		return $flags & $ANIM_DELTA ? [ 0, 0, 0 ] : [ $bone->{pos}->@* ];
	}
	my $pointers = $values + ($flags & $ANIM_ANIMROT ? 6 : 0);
	my @pos      = map { animValue($data, $pointers, $_, $bone->{posScale}[$_]) } 0 .. 2;
	@pos = map { $pos[$_] + $bone->{pos}[$_] } 0 .. 2 unless $flags & $ANIM_DELTA;
	return \@pos;
}

# ExtractAnimValue of public/bone_setup.cpp for frame 0: run-length encoded shorts behind mstudioanim_valueptr_t.
sub animValue($data, $pointers, $axis, $scale) {
	my ($relative) = unpack "x@{[$pointers + 2 * $axis]} s<", $data;
	return 0 if $relative <= 0;
	my $value = $pointers + $relative;
	my $frame = 0;
	while (1) {
		my ($valid, $total) = unpack "x$value C C", $data;
		last if $total > $frame;
		$frame -= $total;
		$value += 2 * ($valid + 1);
		my (undef, $nextTotal) = unpack "x$value C C", $data;
		return 0 if $nextTotal == 0;
	}
	my ($valid) = unpack "x$value C", $data;
	my $slot    = $valid > $frame ? $frame + 1 : $valid;
	my ($raw)   = unpack "x@{[$value + 2 * $slot]} s<", $data;
	return $raw * $scale;
}

sub quaternion48($x, $y, $zw) {
	my @q = (($x - 32768) / 32768, ($y - 32768) / 32768, (($zw & 0x7fff) - 16384) / 16384);
	my $w = sqrt(max(0, 1 - sum0(map { $_ * $_ } @q)));
	return [ @q, $zw & 0x8000 ? -$w : $w ];
}

sub quaternion64($bits) {
	my @q = map { ((($bits >> (21 * $_)) & 0x1fffff) - 1048576) * (1 / 1048576.5) } 0 .. 2;
	my $w = sqrt(max(0, 1 - sum0(map { $_ * $_ } @q)));
	return [ @q, ($bits >> 63) ? -$w : $w ];
}

# AngleQuaternion( RadianEuler ) of mathlib/mathlib_base.cpp.
sub radianEulerQuaternion($x, $y, $z) {
	my ($sr, $cr) = (sin($x / 2), cos($x / 2));
	my ($sp, $cp) = (sin($y / 2), cos($y / 2));
	my ($sy, $cy) = (sin($z / 2), cos($z / 2));
	return [ $sr * $cp * $cy - $cr * $sp * $sy, $cr * $sp * $cy + $sr * $cp * $sy, $cr * $cp * $sy - $sr * $sp * $cy, $cr * $cp * $cy + $sr * $sp * $sy, ];
}

sub halfFloat($bits) {
	my $sign     = $bits & 0x8000 ? -1 : 1;
	my $exponent = ($bits >> 10) & 0x1f;
	my $mantissa = $bits & 0x3ff;
	return $sign * $mantissa * 2**-24 if $exponent == 0;
	return $sign * (1 + $mantissa / 1024) * 2**($exponent - 15);
}

# The material paths a model may show: every texture name under every cdtexture folder.
sub modelMaterials($data, $header) {
	my @textures = map { cString($data, $header->{textureindex} + $_ * $TEXTURE_SIZE + unpack("x@{[$header->{textureindex} + $_ * $TEXTURE_SIZE]} l<", $data)) } 0 .. $header->{numtextures} - 1;
	my @folders  = map { cString($data, unpack("x@{[$header->{cdtextureindex} + 4 * $_]} l<", $data)) } 0 .. $header->{numcdtextures} - 1;
	return [
		map {
			my $texture = $_;
			map { "$_$texture" } @folders
		} @textures
	];
}

sub skinFamilies($data, $header) {
	my $count = $header->{numskinref};
	return [ map { [ unpack "x@{[$header->{skinindex} + 2 * $count * $_]} s<$count", $data ] } 0 .. $header->{numskinfamilies} - 1 ];
}

# The vertex ranges (first index, count) of the default body: model 0 of every body part.
sub defaultBodyRanges($data, $header) {
	my @ranges;
	foreach my $part (0 .. $header->{numbodyparts} - 1) {
		my $partOffset = $header->{bodypartindex} + $part * $BODYPART_SIZE;
		my (undef, $models, undef, $modelIndex) = unpack "x$partOffset l< l< l< l<", $data;
		next unless $models;
		my $model = $partOffset + $modelIndex;
		my ($count, $first) = unpack "x@{[$model + 80]} l< l<", $data;
		push @ranges, [ $first / $VVD_VERTEX_SIZE, $count ] if $count;
	}
	return \@ranges;
}

# The root LOD's vertices of a VVD (fixups applied): position, normal and up to three bone weights each.
sub parseVertices($path, $data) {
	my ($id, $version, undef, undef, $rootCount) = unpack 'a4 l< l< l< l<', $data;
	die "$path is no vertex file\n" unless $id eq 'IDSV';
	my ($fixupCount, $fixupStart, $vertexStart) = unpack 'x48 l< l< l<', $data;
	my @ranges =
	  $fixupCount
	  ? map { [ (unpack "x@{[$fixupStart + 12 * $_]} l< l< l<", $data)[ 1, 2 ] ] } 0 .. $fixupCount - 1
	  : ([ 0, $rootCount ]);
	my @vertices;
	foreach my $range (@ranges) {
		foreach my $index ($range->[0] .. $range->[0] + $range->[1] - 1) {
			my @fields = unpack "x@{[$vertexStart + $index * $VVD_VERTEX_SIZE]} f<3 C3 C f<3 f<3", $data;
			push @vertices,
			  {
				weights  => [ map { [ $fields[ 3 + $_ ], $fields[$_] ] } 0 .. $fields[6] - 1 ],
				position => [ @fields[ 7 .. 9 ] ],
				normal   => [ @fields[ 10 .. 12 ] ],
			  };
		}
	}
	die "$path has " . scalar(@vertices) . " root LOD vertices, its header says $rootCount\n" unless @vertices == $rootCount;
	return \@vertices;
}

# --- Posing ----------------------------------------------------------------------------------------------------

# The default body's vertices skinned with the given bone to entity transforms, with their normals.
sub skinnedGeometry($model, $vertices, $transforms) {
	my $skinning = [ map { skinningTransform($transforms->[$_], $model->{bones}[$_]{poseToBone}) } 0 .. $transforms->$#* ];
	my (@points, @normals);
	foreach my $range ($model->{bodyRanges}->@*) {
		foreach my $vertex ($vertices->@[ $range->[0] .. $range->[0] + $range->[1] - 1 ]) {
			die "$model->{path} has a vertex without bone weights\n" unless $vertex->{weights}->@*;
			my (@point, @normal);
			foreach my $weight ($vertex->{weights}->@*) {
				my ($bone, $amount) = $weight->@*;
				my $transform = $skinning->[$bone] // die "$model->{path} weighs a vertex to unknown bone $bone\n";
				my $p         = applyTransform($transform, $vertex->{position});
				my $n         = rotate($transform->{rot}, $vertex->{normal});
				$point[$_]  += $amount * $p->[$_] foreach 0 .. 2;
				$normal[$_] += $amount * $n->[$_] foreach 0 .. 2;
			}
			push @points,  \@point;
			push @normals, normalized(\@normal);
		}
	}
	die "$model->{path} has no vertices in its default body\n" unless @points;
	return {points => \@points, normals => \@normals};
}

# Bone to entity transforms of a skeleton's pose, parents first.
sub boneTransforms($skeleton) {
	my @transforms;
	foreach my $index (0 .. $skeleton->{bones}->$#*) {
		my $parent = $skeleton->{bones}[$index]{parent};
		die "$skeleton->{path}: bone $index comes before its parent $parent\n" if $parent >= $index;
		my $local = localTransform($skeleton, $index);
		$transforms[$index] = $parent < 0 ? $local : composeTransforms($transforms[$parent], $local);
	}
	return \@transforms;
}

# The transforms of a model worn by a player: bones the player has take the player's, the others follow their
# parent (bone merging of game/client/c_baseanimating.cpp).
sub wornTransforms($model, $playerBones) {
	my @transforms;
	foreach my $index (0 .. $model->{bones}->$#*) {
		my $bone  = $model->{bones}[$index];
		my $local = localTransform($model, $index);
		$transforms[$index] = $playerBones->{$bone->{name}} // ($bone->{parent} < 0 ? $local : composeTransforms($transforms[ $bone->{parent} ], $local));
	}
	return \@transforms;
}

sub localTransform($skeleton, $index) {
	return {rot => quaternionMatrix($skeleton->{pose}[$index]{quat}), pos => $skeleton->{pose}[$index]{pos}};
}

# A bone's transform after its poseToBone matrix: from the model's bind pose to the entity.
sub skinningTransform($boneToEntity, $poseToBone) {
	my $bindRotation = [ map { [ $_->@[ 0 .. 2 ] ] } $poseToBone->@* ];
	my $bindPosition = [ map { $_->[3] } $poseToBone->@* ];
	return composeTransforms($boneToEntity, {rot => $bindRotation, pos => $bindPosition});
}

# QuaternionMatrix of mathlib/mathlib_base.cpp.
sub quaternionMatrix($q) {
	my ($x, $y, $z, $w) = $q->@*;
	return [
		[ 1 - 2 * ($y * $y + $z * $z), 2 * ($x * $y - $w * $z),     2 * ($x * $z + $w * $y) ],
		[ 2 * ($x * $y + $w * $z),     1 - 2 * ($x * $x + $z * $z), 2 * ($y * $z - $w * $x) ],
		[ 2 * ($x * $z - $w * $y),     2 * ($y * $z + $w * $x),     1 - 2 * ($x * $x + $y * $y) ],
	];
}

sub composeTransforms($outer, $inner) {
	return {rot => multiplyMatrices($outer->{rot}, $inner->{rot}), pos => applyTransform($outer, $inner->{pos})};
}

sub applyTransform($transform, $point) {
	my $rotated = rotate($transform->{rot}, $point);
	return [ map { $rotated->[$_] + $transform->{pos}[$_] } 0 .. 2 ];
}

# --- Vectors ---------------------------------------------------------------------------------------------------

sub rotate($matrix, $v) {
	return [ map { $_->[0] * $v->[0] + $_->[1] * $v->[1] + $_->[2] * $v->[2] } $matrix->@* ];
}

sub multiplyMatrices($left, $right) {
	return [
		map {
			my $row = $_;
			[
				map {
					my $column = $_;
					sum0(map { $row->[$_] * $right->[$_][$column] } 0 .. 2)
				} 0 .. 2
			]
		} $left->@*
	];
}

sub dot($u, $v) {
	return $u->[0] * $v->[0] + $u->[1] * $v->[1] + $u->[2] * $v->[2];
}

sub cross($u, $v) {
	return [ $u->[1] * $v->[2] - $u->[2] * $v->[1], $u->[2] * $v->[0] - $u->[0] * $v->[2], $u->[0] * $v->[1] - $u->[1] * $v->[0] ];
}

sub scaled($v, $factor) {
	return [ map { $_ * $factor } $v->@* ];
}

sub normalized($v) {
	my $length = sqrt(dot($v, $v));
	return [ 0, 0, 0 ] if $length < 1e-12;
	return scaled($v, 1 / $length);
}

# The component of $v perpendicular to the unit vector $axis.
sub perpendicularPart($v, $axis) {
	my $along = dot($v, $axis);
	return [ map { $v->[$_] - $along * $axis->[$_] } 0 .. 2 ];
}

sub centroid($points) {
	my @sum = (0, 0, 0);
	foreach my $p ($points->@*) {
		$sum[$_] += $p->[$_] foreach 0 .. 2;
	}
	return scaled(\@sum, 1 / $points->@*);
}

# Eigenvalues and unit eigenvectors of a symmetric matrix (cyclic Jacobi rotations), smallest eigenvalue first.
sub symmetricEigen($matrix) {
	my $size = scalar $matrix->@*;
	my @m    = map { [ $_->@* ] } $matrix->@*;
	my @v    = map {
		my $row = $_;
		[ map { $_ == $row ? 1 : 0 } 0 .. $size - 1 ]
	} 0 .. $size - 1;
	foreach (1 .. 100) {
		my $offDiagonal = sum0(
			map {
				my $p = $_;
				map { $m[$p][$_]**2 } $p + 1 .. $size - 1
			} 0 .. $size - 1
		);
		last if $offDiagonal < 1e-30;
		foreach my $p (0 .. $size - 2) {
			foreach my $q ($p + 1 .. $size - 1) {
				next if abs($m[$p][$q]) < 1e-300;
				my $theta = 0.5 * atan2(2 * $m[$p][$q], $m[$q][$q] - $m[$p][$p]);
				my ($c, $s) = (cos $theta, sin $theta);
				foreach my $k (0 .. $size - 1) {
					($m[$k][$p], $m[$k][$q]) = ($c * $m[$k][$p] - $s * $m[$k][$q], $s * $m[$k][$p] + $c * $m[$k][$q]);
				}
				foreach my $k (0 .. $size - 1) {
					($m[$p][$k], $m[$q][$k]) = ($c * $m[$p][$k] - $s * $m[$q][$k], $s * $m[$p][$k] + $c * $m[$q][$k]);
				}
				foreach my $k (0 .. $size - 1) {
					($v[$k][$p], $v[$k][$q]) = ($c * $v[$k][$p] - $s * $v[$k][$q], $s * $v[$k][$p] + $c * $v[$k][$q]);
				}
			}
		}
	}
	my @order = sort { $m[$a][$a] <=> $m[$b][$b] } 0 .. $size - 1;
	return (
		[ map { $m[$_][$_] } @order ],
		[
			map {
				my $column = $_;
				[ map { $v[$_][$column] } 0 .. $size - 1 ]
			} @order
		]
	);
}

sub covariance($points, $center) {
	my @c = map { [ 0, 0, 0 ] } 0 .. 2;
	foreach my $p ($points->@*) {
		my @d = map { $p->[$_] - $center->[$_] } 0 .. 2;
		foreach my $i (0 .. 2) {
			$c[$i][$_] += $d[$i] * $d[$_] foreach 0 .. 2;
		}
	}
	return [ map { scaled($_, 1 / $points->@*) } @c ];
}

# --- Upright ---------------------------------------------------------------------------------------------------

# The correction that stands a medal prop upright: the rotation whose frame has the medal's face normal as +x and
# its top as +z, and the medal's extents in that frame. The face and top are found on the medal as worn on the
# player's chest, where it faces forward and hangs about upright; a prop shows the model in the pose of its own
# first sequence, which may lie the medal down or turn it around. A best fit rotation carries the frame from the
# worn medal to the prop. The client scales a one-bone model's rotation twice and its translation once
# (game/client/c_baseanimating.cpp), so for those the bone's translation is kept apart as bone_offset.
sub uprightCorrection($model, $vertices, $playerBones) {
	my $propTransforms = boneTransforms($model);
	my $boneOffset     = [ 0, 0, 0 ];
	if ($model->{bones}->@* == 1) {
		$boneOffset     = $propTransforms->[0]{pos};
		$propTransforms = [ {rot => $propTransforms->[0]{rot}, pos => [ 0, 0, 0 ]} ];
	}
	my $prop       = skinnedGeometry($model, $vertices, $propTransforms);
	my $worn       = skinnedGeometry($model, $vertices, wornTransforms($model, $playerBones));
	my $wornFrame  = uprightFrame($worn->{points}, $worn->{normals});
	my $wornToProp = bestFitRotation($worn->{points}, $prop->{points});
	my $frame      = [ map { rotate($wornToProp, $_) } $wornFrame->@* ];

	my @upright = map { rotate($frame, $_) } $prop->{points}->@*;
	my @low     = map {
		my $axis = $_;
		min(map { $_->[$axis] } @upright)
	} 0 .. 2;
	my @high = map {
		my $axis = $_;
		max(map { $_->[$axis] } @upright)
	} 0 .. 2;
	my $middle = [ map { ($low[$_] + $high[$_]) / 2 } 0 .. 2 ];
	return {
		rotation   => frameAngles($frame),
		center     => $middle,
		boneOffset => rotate($frame, $boneOffset),
		depth      => $middle->[0] - $low[0],
		height     => $high[2] - $low[2],
	};
}

# The rows of the upright frame of a worn medal: face normal, left, up.
sub uprightFrame($points, $normals) {
	my $face = faceNormal($points, $normals);
	my $up   = outlineUp($points, $face);
	return [ $face, cross($up, $face), $up ];
}

# The rotation that best carries the points of $from onto the corresponding points of $to (Horn's quaternion
# method): exact for a rigid model, a least squares fit for one its bones bend.
sub bestFitRotation($from, $to) {
	my ($fromCenter, $toCenter) = (centroid($from), centroid($to));
	my @s = map { [ 0, 0, 0 ] } 0 .. 2;
	foreach my $index (0 .. $from->$#*) {
		my @a = map { $from->[$index][$_] - $fromCenter->[$_] } 0 .. 2;
		my @b = map { $to->[$index][$_] - $toCenter->[$_] } 0 .. 2;
		foreach my $row (0 .. 2) {
			$s[$row][$_] += $a[$row] * $b[$_] foreach 0 .. 2;
		}
	}
	my ($xx, $xy, $xz, $yx, $yy, $yz, $zx, $zy, $zz) = map { $_->@* } @s;
	my $n = [
		[ $xx + $yy + $zz, $yz - $zy,       $zx - $xz,        $xy - $yx ],
		[ $yz - $zy,       $xx - $yy - $zz, $xy + $yx,        $zx + $xz ],
		[ $zx - $xz,       $xy + $yx,       -$xx + $yy - $zz, $yz + $zy ],
		[ $xy - $yx,       $zx + $xz,       $yz + $zy,        -$xx - $yy + $zz ],
	];
	my (undef, $vectors) = symmetricEigen($n);
	my ($w, $x, $y, $z) = $vectors->[-1]->@*;
	return quaternionMatrix([ $x, $y, $z, $w ]);
}

# The face normal, pointing forward (+x, the way a worn medal faces). A first guess is the posed model's thinnest
# axis; the vertices whose normals point straight back from it make up the flat back, and the plane through them
# gives the normal. The plane of their positions is used, not the mean of their normals: vertex normals at the
# back's rim are bent towards the sides.
sub faceNormal($points, $normals) {
	my (undef, $axes) = symmetricEigen(covariance($points, centroid($points)));
	my $guess = forward($axes->[0]);
	my @back  = map { $points->[$_] } grep { dot($normals->[$_], $guess) < -$BACK_NORMAL_COSINE } 0 .. $points->$#*;
	return $guess if @back < 3;
	my ($spread, $backAxes) = symmetricEigen(covariance(\@back, centroid(\@back)));
	return $guess if $spread->[1] < 1e-6 || $spread->[0] > 0.1 * $spread->[1];
	return forward($backAxes->[0]);
}

sub forward($axis) {
	return $axis->[0] < 0 ? scaled($axis, -1) : $axis;
}

# The up axis in the face plane. The posed model's +z (a worn medal hangs about upright) is the first guess; the
# axes of the outline (the convex hull of the vertices seen from the front) replace it when they are clearly
# more mirror-symmetric. A symmetric outline has its symmetry axis as a principal axis of its area.
sub outlineUp($points, $face) {
	my $guess = normalized(perpendicularPart([ 0, 0, 1 ], $face));
	die "The medal faces straight up or down\n" unless dot($guess, $guess) > 0;
	my $left = cross($guess, $face);
	my $hull = convexHull([ map { [ dot($_, $left), dot($_, $guess) ] } $points->@* ]);
	return $guess if $hull->@* < 3;

	my ($xx, $yy, $xy, $center) = polygonCentralMoments($hull);
	my $principal  = 0.5 * atan2(2 * $xy, $xx - $yy);
	my @candidates = grep { abs($_) <= $SYMMETRY_SEARCH_DEG * $PI / 180 } map { wrapHalfTurn($principal + $_ * $PI / 2 - $PI / 2) } 0 .. 3;
	my $best       = 0;
	my $bestScore  = mirrorAsymmetry($hull, $center, 0);
	foreach my $candidate (@candidates) {
		my $score = mirrorAsymmetry($hull, $center, $candidate);
		($best, $bestScore) = ($candidate, $score) if $score < 0.5 * $bestScore;
	}
	return normalized([ map { -sin($best) * $left->[$_] + cos($best) * $guess->[$_] } 0 .. 2 ]);
}

# An angle in (-pi/2, pi/2]: axes have no direction.
sub wrapHalfTurn($angle) {
	$angle -= $PI while $angle > $PI / 2;
	$angle += $PI while $angle <= -$PI / 2;
	return $angle;
}

# How far the outline is from mirror symmetry about the line through $center tilted by $tilt from the vertical:
# the mean distance of its mirrored corners from the outline, relative to the outline's size.
sub mirrorAsymmetry($hull, $center, $tilt) {
	my @axis  = (-sin($tilt), cos($tilt));
	my @edges = map {
		my ($p, $q) = ($hull->[$_], $hull->[ ($_ + 1) % @$hull ]);
		my @normal = ($q->[1] - $p->[1], $p->[0] - $q->[0]);
		my $length = sqrt($normal[0]**2 + $normal[1]**2);
		$length > 1e-9 ? [ $normal[0] / $length, $normal[1] / $length, ($normal[0] * $p->[0] + $normal[1] * $p->[1]) / $length ] : ();
	} 0 .. $hull->$#*;
	my ($total, $size) = (0, 0);
	foreach my $corner ($hull->@*) {
		my @d      = ($corner->[0] - $center->[0], $corner->[1] - $center->[1]);
		my $along  = $d[0] * $axis[0] + $d[1] * $axis[1];
		my @mirror = map { $center->[$_] + 2 * $along * $axis[$_] - $d[$_] } 0 .. 1;
		$total += abs(max(map { $_->[0] * $mirror[0] + $_->[1] * $mirror[1] - $_->[2] } @edges));
		$size = max($size, sqrt($d[0]**2 + $d[1]**2));
	}
	return $total / @$hull / ($size || 1);
}

# Andrew's monotone chain; the hull counter-clockwise without repeated points.
sub convexHull($points) {
	my @sorted = sort { $a->[0] <=> $b->[0] || $a->[1] <=> $b->[1] } $points->@*;
	my $turn   = sub($o, $p, $q) { ($p->[0] - $o->[0]) * ($q->[1] - $o->[1]) - ($p->[1] - $o->[1]) * ($q->[0] - $o->[0]) };
	my (@lower, @upper);
	foreach my $p (@sorted) {
		pop @lower while @lower >= 2 && $turn->($lower[-2], $lower[-1], $p) <= 0;
		push @lower, $p;
	}
	foreach my $p (reverse @sorted) {
		pop @upper while @upper >= 2 && $turn->($upper[-2], $upper[-1], $p) <= 0;
		push @upper, $p;
	}
	pop @lower;
	pop @upper;
	return [ @lower, @upper ];
}

# Second moments of a polygon's area about its centroid (Ixx, the spread along x, then Iyy and Ixy) and the centroid.
sub polygonCentralMoments($polygon) {
	my ($area, $cx, $cy, $sxx, $syy, $sxy) = (0) x 6;
	foreach my $i (0 .. $polygon->$#*) {
		my ($x0, $y0) = $polygon->[$i]->@*;
		my ($x1, $y1) = $polygon->[ ($i + 1) % @$polygon ]->@*;
		my $c = $x0 * $y1 - $x1 * $y0;
		$area += $c / 2;
		$cx   += ($x0 + $x1) * $c / 6;
		$cy   += ($y0 + $y1) * $c / 6;
		$sxx  += ($x0 * $x0 + $x0 * $x1 + $x1 * $x1) * $c / 12;
		$syy  += ($y0 * $y0 + $y0 * $y1 + $y1 * $y1) * $c / 12;
		$sxy  += ($x0 * $y1 + 2 * $x0 * $y0 + 2 * $x1 * $y1 + $x1 * $y0) * $c / 24;
	}
	die "The medal's outline has no area\n" if abs($area) < 1e-12;
	($cx, $cy) = ($cx / $area, $cy / $area);
	return ($sxx - $area * $cx * $cx, $syy - $area * $cy * $cy, $sxy - $area * $cx * $cy, [ $cx, $cy ]);
}

# The QAngle (pitch yaw roll, degrees) of a rotation given by its rows: MatrixAngles of mathlib, whose columns are
# forward, left and up.
sub frameAngles($frame) {
	my @forward = map { $_->[0] } $frame->@*;
	my @left    = map { $_->[1] } $frame->@*;
	my @up      = map { $_->[2] } $frame->@*;
	my $degrees = 180 / $PI;
	return [ atan2(-$forward[2], sqrt($forward[0]**2 + $forward[1]**2)) * $degrees, atan2($forward[1], $forward[0]) * $degrees, atan2($left[2], $up[2]) * $degrees, ];
}

# --- Correction per look ---------------------------------------------------------------------------------------

# The model a look spawns and its correction, or the reason it has none. Per-class sets spawn the first class model
# with one bone (the client scales those uniformly), else the first class model there is.
sub lookGeometry($game, $look) {
	my @found = grep { defined $_->{data} } map { +{$_->%*, data => gameFile($game, $_->{path})} } $look->{models}->@*;
	return {problem => "the game has no $look->{models}[0]{path}"} unless @found;
	my %parsed = map {
		$_->{path} => attempt(sub() { parseModel($_->{path}, $_->{data}) })
	} @found;
	my @usable = grep { $parsed{$_->{path}}{value} } @found;
	return {problem => $parsed{$found[0]{path}}{error}} unless @usable;
	my $spawn  = (first { $parsed{$_->{path}}{value}{bones}->@* == 1 } @usable) // $usable[0];
	my $model  = $parsed{$spawn->{path}}{value};
	my $result = attempt(
		sub() {
			my $vertexPath = $model->{path} =~ s/\.mdl\z/.vvd/ir;
			my $vertexData = gameFile($game, $vertexPath) // die "the game has no $vertexPath\n";
			return uprightCorrection($model, parseVertices($vertexPath, $vertexData), $game->{skeletons}{$spawn->{class}});
		}
	);
	return {model => $model, correction => $result->{value}, problem => $result->{error}};
}

# Runs $code: its value, or the message it died with.
sub attempt($code) {
	my $outcome;
	try {
		$outcome = {value => $code->()};
	}
	catch ($error) {
		chomp $error;
		$outcome = {error => $error};
	}
	return $outcome;
}

# --- Materials -------------------------------------------------------------------------------------------------

# Whether a material of the model tints with the paint of its owner (the ItemTintColor proxy), following patch
# materials to the material they include.
sub isPaintable($game, $model) {
	foreach my $material ($model->{materials}->@*) {
		my $path = 'materials/' . ($material =~ tr{\\}{/}r =~ s{^/+}{}r) . '.vmt';
		return 1 if materialTints($game, $path, 0);
	}
	return 0;
}

sub materialTints($game, $path, $depth) {
	die "Materials include each other deeper than 8 levels at $path\n" if $depth > 8;
	my $text = gameFile($game, $path);
	return 0 unless defined $text;
	my $root = parseKeyValues(decode('UTF-8', $text =~ s/\A\xef\xbb\xbf//r));
	my ($shader, $body) = ($root->[0] // [])->@*;
	return 0 unless ref $body;
	if (lc $shader eq 'patch') {
		my $include = kvGet($body, 'include');
		return 1 if hasTintProxy($body);
		return defined $include ? materialTints($game, $include =~ tr{\\}{/}r, $depth + 1) : 0;
	}
	return hasTintProxy($body);
}

sub hasTintProxy($node) {
	foreach my $pair ($node->@*) {
		next unless ref $pair->[1];
		return 1 if lc $pair->[0] eq 'proxies' && kvGet($pair->[1], 'ItemTintColor');
		return 1 if hasTintProxy($pair->[1]);
	}
	return 0;
}

# --- Rules -----------------------------------------------------------------------------------------------------

# The hand-kept category rules: league blocks in file order, each with the regexes that claim item names for it,
# competition rules and per-look overrides. The competition rules of the [*] block follow every league's own,
# except in leagues marked "events", whose medals name events rather than formats. See the head of the rules
# file for its format.
sub readRules($path) {
	my @leagues;
	my $shared     = {label => '*', matches => [], competitions => [], looks => []};
	my $lineNumber = 0;
	foreach my $line (split /\n/, decode('UTF-8', readFile($path))) {
		$lineNumber++;
		$line =~ s/\s+\z//;
		next if $line =~ /\A\s*(?:#|\z)/;
		my $where = "$path:$lineNumber";
		if ($line eq '[*]') {
			push @leagues, $shared;
			next;
		}
		if ($line =~ /\A\[(.+)\]\z/) {
			push @leagues, {label => checkedLabel($1, $where), matches => [], competitions => [], looks => []};
			next;
		}
		die "$where: a rule outside a [league] block\n" unless @leagues;
		my $league = $leagues[-1];
		if ($line eq 'events') {
			$league->{events} = 1;
		}
		elsif ($line =~ /\Amatch\s+(.+)\z/) {
			die "$where: the [*] block claims no names\n" if $league == $shared;
			push $league->{matches}->@*, compiledRegex($1, $where);
		}
		elsif ($line =~ /\Acompetition\s+(.+?)\s+=>\s+(.+)\z/) {
			push $league->{competitions}->@*, {regex => compiledRegex($1, $where), label => $2};
		}
		elsif ($line =~ /\Alook\s+(\S+)\s+(league|competition|entry)\s+(.+)\z/) {
			push $league->{looks}->@*, {regex => compiledRegex($1, $where), field => $2, value => $3};
		}
		else {
			die "$where: unknown rule: $line\n";
		}
	}
	@leagues = grep { $_ != $shared } @leagues;
	die "$path has no league blocks\n" unless @leagues;
	push $_->{competitions}->@*, $shared->{competitions}->@* foreach grep { !$_->{events} } @leagues;
	push $leagues[0]{looks}->@*, $shared->{looks}->@*;
	die "$path: the last league block must match every name (match ^) so no medal is left without a league\n"
	  unless grep { 'any medal name' =~ $_ } $leagues[-1]{matches}->@*;
	return \@leagues;
}

sub compiledRegex($source, $where) {
	my $compiled = attempt(sub() { qr/$source/i });
	die "$where: bad regex $source: $compiled->{error}\n" if defined $compiled->{error};
	return $compiled->{value};
}

sub checkedLabel($label, $where) {
	die "$where: label '$label' is longer than $MENU_LINE_BYTES bytes\n" if length(Encode::encode('UTF-8', $label)) > $MENU_LINE_BYTES;
	die "$where: label '$label' has a double quote\n"                    if $label =~ /"/;
	return $label;
}

# --- Names -----------------------------------------------------------------------------------------------------

# An item name taken apart: league (by the rules), the period at its end (season, year; else the description when
# it names nothing but a period, like "Season 18"), the competition (by the league's rules, else the event's name)
# and the award that is left.
sub parseItemName($rules, $name, $description) {
	my $rest   = $name =~ s/\ATournamentMedal\s*-\s*//r;
	my $league = first {
		my $block = $_;
		grep { $rest =~ $_ } $block->{matches}->@*
	} $rules->@*;
	my $match = first { $rest =~ $_ } $league->{matches}->@*;
	$rest = tidyText($rest =~ s/$match//r);
	my $period = cutPeriod(\$rest) // periodOnly($description);
	my $competition;
	foreach my $rule ($league->{competitions}->@*) {
		my @captures = $rest =~ $rule->{regex};
		next unless @captures;
		$competition = $rule->{label} =~ s{\$(\d)}{$captures[$1 - 1] // ''}ger;
		$rest        = tidyText($rest =~ s/$rule->{regex}//r);
		last;
	}
	if (!defined $competition) {
		my $event = eventName($rest);
		$rest        = tidyText(substr $rest, length $event) if defined $event;
		$competition = defined $event ? editionless($event) : $league->{events} ? $league->{label} : $LEAGUE_ITSELF;
	}
	return {
		league      => $league->{label},
		competition => tidyText($competition),
		award       => tidyText(normalizedPlaces($rest =~ s/\bMedal\b//gir)),
		period      => $period,
	};
}

# Cuts the period from the end of a name: "Season 18", "Autumn 2018", "2024".
sub cutPeriod($nameRef) {
	my $period;
	if ($$nameRef =~ s/\s*\bSeason\s*(\d+)\s*\z//i) {
		$period = {kind => 'Season', number => $1};
	}
	elsif ($$nameRef =~ s/\s*\b((?:Spring|Summer|Autumn|Fall|Winter|AFS)\s+)?((?:19|20)\d\d)\s*\z//i) {
		$period = $1 ? {kind => 'text', text => "$1$2"} : {kind => 'Year', number => $2};
	}
	return $period;
}

# The period a text names when it names nothing else: "Season 18", "Autumn 2018".
sub periodOnly($text) {
	my $rest   = $text // 'no period';
	my $period = cutPeriod(\$rest);
	return length $rest ? undef : $period;
}

# "First Place" and "1st Place" read the same in labels.
sub normalizedPlaces($text) {
	my %ordinal = (first => '1st', second => '2nd', third => '3rd', fourth => '4th');
	return $text =~ s/\b(First|Second|Third|Fourth)(?=\s+Place\b)/$ordinal{lc $1}/gir;
}

sub eventName($text) {
	my ($event) = $text =~ /\A(.*?)\s*(?:$AWARD_WORDS|$DIVISION_WORDS)/;
	$event //= $text;
	$event = tidyText($event);
	return length $event ? $event : undef;
}

# An event's name without its edition numbers: "Insomnia 61" and "Insomnia 63" are one event.
sub editionless($event) {
	my $name = tidyText(join ' ', grep { !/\A#?\d+\z/ } split ' ', $event);
	return length $name ? $name : $event;
}

sub tidyText($text) {
	$text =~ s/\s+-\s+/ /g;
	$text =~ s/\s+/ /g;
	$text =~ s/\A[\s:,-]+|[\s:,-]+\z//g;
	return $text;
}

# --- Catalog ---------------------------------------------------------------------------------------------------

# Every look with its correction, categories and styles, and what could not be corrected.
sub buildCatalog($game, $rules) {
	my $items      = medalItems($game);
	my $looks      = collectLooks($items);
	my %parsedName = map { $_->{defindex} => parseItemName($rules, $_->{name}, $_->{description}) } $items->@*;
	my (@entries, @uncorrected);
	foreach my $look (map { $looks->{$_} } sort keys $looks->%*) {
		my $geometry = lookGeometry($game, $look);
		if (!$geometry->{correction}) {
			push @uncorrected, {key => $look->{key}, problem => $geometry->{problem}};
			next;
		}
		push @entries, describeLook($game, $rules, $look, $geometry, \%parsedName);
	}
	disambiguateEntries(\@entries);
	return {
		build          => $game->{build},
		paints         => paintNames($game),
		looks          => \@entries,
		uncorrected    => \@uncorrected,
		itemCount      => scalar $items->@*,
		modellessItems => [ map { $_->{name} } grep { !$_->{shows}->@* } $items->@* ],
	};
}

# A look's table entry: model, categories, correction and styles.
sub describeLook($game, $rules, $look, $geometry, $parsedName) {
	my @items      = uniqueItems($look->{shows});
	my $overrides  = lookOverrides($rules, $look->{key});
	my $categories = lookCategories([ map { $parsedName->{$_->{defindex}} } @items ], $overrides);
	my $context    = {$categories->[0]->%*, parsedName => $parsedName};
	my $model      = $geometry->{model};
	my $groups     = styleGroups($look, $model, $parsedName);
	my @styleNames = uniq map { $_->{styleName} // () } grep { $_->{ownModel} } $look->{shows}->@*;
	my $template   = $overrides->{entry} // (@styleNames == 1 ? "{award} ($styleNames[0])" : '{award}');

	foreach my $group ($groups->@*) {
		$group->{entry}      = shortened($template =~ s/\{award\}/$group->{entry}/gr);
		$group->{awarded}    = awardedText($context, $group->{items});
		$group->{periodSpan} = periodText([ map { $parsedName->{$_->{defindex}}{period} // () } $group->{items}->@* ], 1);
	}
	return {
		key        => $look->{key},
		model      => $model->{path},
		categories => $categories,
		bones      => scalar $model->{bones}->@*,
		correction => $geometry->{correction},
		paintable  => isPaintable($game, $model),
		groups     => $groups,
		designYear => scalar($look->{key} =~ /(?:\A|_)((?:19|20)\d\d)(?:_|\z)/) ? $1 : undef,
	};
}

sub uniqueItems($shows) {
	my %seen;
	return grep { !$seen{$_->{defindex}}++ } map { $_->{item} } $shows->@*;
}

# Every league and competition whose medals show the look, each once: the one with the most medals first (ties
# alphabetically), the others sorted. A look rule's league replaces every medal's league, its competition the
# competition of the medals of the look's main league.
sub lookCategories($names, $overrides) {
	my @leagues    = map { $overrides->{league} // $_->{league} } $names->@*;
	my $mainLeague = mostCommon(@leagues);
	my %count;
	foreach my $index (0 .. $names->$#*) {
		my $competition = $leagues[$index] eq $mainLeague ? $overrides->{competition} // $names->[$index]{competition} : $names->[$index]{competition};
		$count{shortened($leagues[$index]) . "\0" . shortened($competition)}++;
	}
	my ($main, @others) = sort { $count{$b} <=> $count{$a} || $a cmp $b } keys %count;
	return [ map { my ($league, $competition) = split /\0/; {league => $league, competition => $competition} } $main, sort @others ];
}

# The look rules of all league blocks for one look key: the first rule per field wins.
sub lookOverrides($rules, $key) {
	my %overrides;
	foreach my $rule (map { $_->{looks}->@* } $rules->@*) {
		$overrides{$rule->{field}} //= $rule->{value} if $key =~ $rule->{regex};
	}
	return \%overrides;
}

# The most frequent value, ties broken alphabetically.
sub mostCommon(@values) {
	my %count;
	$count{$_}++ foreach @values;
	my ($winner) = sort { $count{$b} <=> $count{$a} || $a cmp $b } keys %count;
	return $winner;
}

# The picker entries (groups) of a look and their styles:
# - items with styles that pick skins (class logos): one group, a style per item style;
# - items that set a skin: a group per skin, labelled by the award words its items share;
# - items without a skin: a group with a RED and a BLU style when the model has team skins, else one style.
sub styleGroups($look, $model, $parsedName) {
	my @shows    = $look->{shows}->@*;
	my @styled   = grep { defined $_->{styleIndex} && !$_->{ownModel} && defined $_->{skin} } @shows;
	my %isStyled = map  { $_ => 1 } @styled;
	my @rest     = grep { !$isStyled{$_} } @shows;
	my %bySkin;
	push $bySkin{$_->{skin} // 'none'}->@*, $_ foreach @rest;

	my @lookItems  = uniqueItems(\@shows);
	my @allAwards  = map { $parsedName->{$_->{defindex}}{award} } @lookItems;
	my $lookLabel  = withoutStopWords(commonWords(@allAwards));
	my $lookEntry  = length $lookLabel ? $lookLabel : majorityWords(@allAwards) || mostCommon(map { $parsedName->{$_->{defindex}}{competition} } @lookItems);
	my $lookShared = commonWords(map { describedName($parsedName->{$_->{defindex}}) } @lookItems);
	my @groups;
	if (@styled) {
		my %styleBySkin;
		$styleBySkin{$_->{skin}} //= $_ foreach sort { $a->{styleIndex} <=> $b->{styleIndex} } @styled;
		my @styles = map {
			my $label = $styleBySkin{$_}{styleName} // "Style $styleBySkin{$_}{styleIndex}";
			{key => slug($label), skin => $_, label => shortened($label), team => 'none'}
		} sort { $a <=> $b } keys %styleBySkin;
		push @groups, {key => 'styles', entry => $lookEntry, styles => \@styles, items => [ uniqueItems(\@styled) ]};
	}
	foreach my $skin (sort { $a <=> $b } grep { $_ ne 'none' } keys %bySkin) {
		my @items     = uniqueItems($bySkin{$skin});
		my @described = map { describedName($parsedName->{$_->{defindex}}) } @items;
		my $award =
			 withoutStopWords(distinctWords(\@described,                   "$lookShared $lookLabel"))
		  || withoutStopWords(distinctWords([ majorityWords(@described) ], "$lookShared $lookLabel"))
		  || withoutStopWords(mostCommon(map { $parsedName->{$_->{defindex}}{competition} } @items) // '')
		  || withoutStopWords(distinctWords([ mostCommon(map { $parsedName->{$_->{defindex}}{award} } @items) // '' ], $lookLabel));
		my $label = length $award ? $award : "Skin $skin";
		my $entry = join ' ', grep { length } $label, $lookLabel;
		push @groups, {key => slug($award), entry => $entry, items => \@items, styles => [ {key => slug($award), skin => $skin, label => shortened($label), team => 'none'} ]};
	}
	if ($bySkin{none}) {
		my @items = uniqueItems($bySkin{none});
		my @styles =
		  $model->{skinFamilies}->@* >= 2
		  ? ({key => 'red', skin => 0, label => 'RED', team => 'red'}, {key => 'blu', skin => 1, label => 'BLU', team => 'blu'})
		  : ({key => 'skin0', skin => 0, label => shortened($lookEntry), team => 'none'});
		push @groups, {key => @styles > 1 ? 'team' : 'default', entry => $lookEntry, items => \@items, styles => \@styles};
	}
	return uniqueStyleKeys(\@groups);
}

# Style and group keys unique within the look: a repeated or empty key falls back to skin<N>.
sub uniqueStyleKeys($groups) {
	my (%usedStyle, %usedGroup);
	foreach my $style (map { $_->{styles}->@* } $groups->@*) {
		my $key = length $style->{key} && !$usedStyle{$style->{key}} ? $style->{key} : "skin$style->{skin}";
		die "Two styles of a look end up as $key\n" if $usedStyle{$key}++;
		$style->{key} = $key;
	}
	foreach my $group ($groups->@*) {
		my $key = length $group->{key} && !$usedGroup{$group->{key}} ? $group->{key} : $group->{styles}[0]{key};
		die "Two picker entries of a look end up as $key\n" if $usedGroup{$key}++;
		$group->{key} = $key;
	}
	return $groups;
}

# The words every text has, in the order of the first.
sub commonWords(@texts) {
	return '' unless @texts;
	my @sets = map {
		+{map { lc($_) => 1 } split ' ', $_}
	} @texts;
	my %seen;
	return join ' ', grep {
		my $word = lc;
		!$seen{$word}++ && !grep { !$_->{$word} } @sets
	} split ' ', $texts[0];
}

# The words every text has that the look's shared label lacks.
sub distinctWords($texts, $lookLabel) {
	my %shared = map { lc($_) => 1 } split ' ', $lookLabel;
	return join ' ', grep { !$shared{lc $_} } split ' ', commonWords($texts->@*);
}

# League and award of a parsed item name. The competition is left out: a look is listed under all its
# competitions, so a label naming one would mislead in the others.
sub describedName($name) {
	return join ' ', $name->{league}, $name->{award};
}

# The words more than half of the texts have, without numbers, in the order of the most common text.
sub majorityWords(@texts) {
	return '' unless @texts;
	my %count;
	foreach my $text (@texts) {
		my %once = map { lc($_) => 1 } split ' ', $text;
		$count{$_}++ foreach keys %once;
	}
	my %seen;
	my @words = grep { my $word = lc; !$seen{$word}++ && $count{$word} * 2 > @texts && !/\A\d+\z/ } split ' ', mostCommon(@texts);
	return withoutStopWords(join ' ', @words);
}

# Words that say nothing in a menu label, and bare numbers.
sub withoutStopWords($text) {
	return join ' ', grep { !/\A(?:Division|Medal|Season|\d+)\z/i } split ' ', $text;
}

sub slug($text) {
	my $slug = lc($text) =~ s/[^a-z0-9]+/_/gr;
	return $slug =~ s/\A_+|_+\z//gr;
}

# A label cut to a menu line at a word boundary.
sub shortened($label) {
	$label =~ s/"/'/g;
	return $label if length(Encode::encode('UTF-8', $label)) <= $MENU_LINE_BYTES;
	my $cut = '';
	foreach my $word (split ' ', $label) {
		last if length(Encode::encode('UTF-8', "$cut $word...")) > $MENU_LINE_BYTES;
		$cut = length $cut ? "$cut $word" : $word;
	}
	return "$cut...";
}

# Entries of a competition that read the same get the model's design year, else their seasons, else the words of
# their look keys the others lack, else the look key. An entry reads the same in every category of its look, so a
# suffix one competition needs shows in all of them; the passes repeat until no competition has two alike.
sub disambiguateEntries($entries) {
	foreach my $pass (1 .. 4) {
		my %byPlace;
		foreach my $look ($entries->@*) {
			foreach my $category ($look->{categories}->@*) {
				push $byPlace{"$category->{league}\0$category->{competition}"}->@*, map { [ $look, $_ ] } $look->{groups}->@*;
			}
		}
		my %suffixOf;
		foreach my $place (map { $byPlace{$_} } sort keys %byPlace) {
			my %sameEntry;
			push $sameEntry{lc $_->[1]{entry}}->@*, $_ foreach $place->@*;
			foreach my $clash (map { $sameEntry{$_} } sort keys %sameEntry) {
				next if $clash->@* < 2;
				my @suffixes = $pass < 4 ? firstDistinctSuffixes($clash) : map { "$_->[0]{key}, $_->[1]{key}" } $clash->@*;
				$suffixOf{$clash->[$_][1]} //= [ $clash->[$_][1], $suffixes[$_] ] foreach 0 .. $clash->$#*;
			}
		}
		return unless %suffixOf;
		foreach my $pair (values %suffixOf) {
			my ($group, $suffix) = $pair->@*;
			$group->{entry} = shortened("$group->{entry} ($suffix)");
		}
	}
	return;
}

# For entries that read the same: the first kind of suffix that tells all of them apart.
sub firstDistinctSuffixes($clash) {
	my @keyWords = map { [ split /_+/, $_->[0]{key} ] } $clash->@*;
	my %keyWordCount;
	foreach my $words (@keyWords) {
		$keyWordCount{$_}++ foreach uniq $words->@*;
	}
	my @kinds = (
		[ map { $_->[0]{designYear} ? "$_->[0]{designYear} design" : '' } $clash->@* ],
		[ map { $_->[1]{periodSpan} // '' } $clash->@* ],
		[
			map {
				join ' ',
				  grep { $keyWordCount{$_} < $clash->@* }
				  $_->@*
			} @keyWords
		],
	);
	foreach my $suffixes (@kinds) {
		my %seen;
		return $suffixes->@* unless grep { !length || $seen{$_}++ } $suffixes->@*;
	}
	return map { "$_->[0]{key}, $_->[1]{key}" } $clash->@*;
}

# --- Awarded ---------------------------------------------------------------------------------------------------

# What a picker entry's medals were awarded for and when, short enough for a menu line: the awards with their
# seasons or years, then less detail until it fits. Awards of another competition or league than the look's
# name it.
sub awardedText($context, $items) {
	my (%periodsByAward, @order);
	foreach my $item ($items->@*) {
		my $name  = $context->{parsedName}{$item->{defindex}};
		my $award = join ' ', grep { length } ($name->{league} ne $context->{league} ? $name->{league} : ''),
		  ($name->{competition} ne $context->{competition} ? $name->{competition} : ''), $name->{award};
		$award = $name->{competition} unless length $award;
		push @order, $award unless $periodsByAward{$award};
		push $periodsByAward{$award}->@*, $name->{period} // ();
	}
	my @awards       = sort { lc $a cmp lc $b } @order;
	my @allPeriods   = map  { $_->@* } values %periodsByAward;
	my @merged       = mergedNumbers(@awards);
	my $shared       = commonWords(@awards);
	my @competitions = uniq sort map { $context->{parsedName}{$_->{defindex}}{competition} } $items->@*;
	my $named        = summaryText($shared, @competitions > 1 ? 'in ' . joinedRanges(@competitions)             : @awards > 1 ? scalar(@awards) . ' awards' : '');
	my $counted      = summaryText($shared, @competitions > 1 ? 'in ' . scalar(@competitions) . ' competitions' : @awards > 1 ? scalar(@awards) . ' awards' : '');
	my @candidates   = (
		join(
			'; ',
			map {
				join ', ', grep { length } $_,
				  periodText($periodsByAward{$_}, 0)
			} @awards
		),
		join('; ', grep { length } join(', ', @merged), periodText(\@allPeriods, 0)),
		join('; ', grep { length } join(', ', @merged), periodText(\@allPeriods, 1)),
		join('; ', grep { length } $named,              periodText(\@allPeriods, 0)),
		join('; ', grep { length } $named,              periodText(\@allPeriods, 1)),
		join('; ', grep { length } $counted,            periodText(\@allPeriods, 1)),
	);
	my $fitting = first { length(Encode::encode('UTF-8', $_)) <= $MENU_LINE_BYTES } @candidates;
	return $fitting // shortened($candidates[-1]);
}

# The award words all medals share and how widely they were awarded: "Gold in 6v6 and Highlander", "Gold, 9 awards".
sub summaryText($shared, $spread) {
	return ucfirst join(($spread =~ /\Ain / ? ' ' : ', '), grep { length } $shared, $spread);
}

# Texts that differ in one number only are merged: "Division 1 Gold", "Division 2 Gold", "Division 4 Gold" become
# "Division 1-2 and 4 Gold".
sub mergedNumbers(@texts) {
	my (%numbersByShape, %firstSeen);
	foreach my $index (0 .. $#texts) {
		my ($before, $number, $after) = $texts[$index] =~ /\A(.*?)(\d+)(\D*)\z/;
		my $shape = defined $number ? "$before\0$after" : $texts[$index];
		$firstSeen{$shape} //= $index;
		push $numbersByShape{$shape}->@*, $number if defined $number;
	}
	return map {
		my ($before, $after) = split /\0/, $_, 2;
		$numbersByShape{$_} ? $before . joinedRanges(numberRanges($numbersByShape{$_}->@*)) . ($after // '') : $_;
	} sort { $firstSeen{$a} <=> $firstSeen{$b} } keys %firstSeen;
}

# Seasons and years as compact text: "Seasons 8-17 and 31-50", "2019-2021", "Autumn 2022". With $spanOnly the
# first to the last: "Seasons 8-50".
sub periodText($periods, $spanOnly) {
	my %numbersByKind;
	my @texts;
	foreach my $period ($periods->@*) {
		if ($period->{kind} eq 'text') {
			push @texts, $period->{text};
		}
		else {
			push $numbersByKind{$period->{kind}}->@*, $period->{number};
		}
	}
	my @parts;
	if (my $seasons = $numbersByKind{Season}) {
		my @ranges = $spanOnly ? spanRange($seasons->@*) : numberRanges($seasons->@*);
		push @parts, (@ranges > 1 || $ranges[0] =~ /-/ ? 'Seasons ' : 'Season ') . joinedRanges(@ranges);
	}
	if (my $years = $numbersByKind{Year}) {
		push @parts, joinedRanges($spanOnly ? spanRange($years->@*) : numberRanges($years->@*));
	}
	if ($spanOnly && @texts) {
		my @years = map { /((?:19|20)\d\d)/ ? $1 : () } @texts;
		push @parts, joinedRanges(spanRange(@years, ($numbersByKind{Year} // [])->@*)) if @years && !$numbersByKind{Year};
	}
	else {
		push @parts, uniq sort @texts;
	}
	return join ', ', @parts;
}

sub numberRanges(@numbers) {
	my @sorted = uniq sort { $a <=> $b } @numbers;
	my @ranges;
	foreach my $number (@sorted) {
		if (@ranges && $ranges[-1][1] == $number - 1) {
			$ranges[-1][1] = $number;
		}
		else {
			push @ranges, [ $number, $number ];
		}
	}
	return map { $_->[0] == $_->[1] ? $_->[0] : "$_->[0]-$_->[1]" } @ranges;
}

sub spanRange(@numbers) {
	my ($low, $high) = (min(@numbers), max(@numbers));
	return $low == $high ? ($low) : ("$low-$high");
}

sub joinedRanges(@ranges) {
	return $ranges[0] if @ranges == 1;
	return join(', ', @ranges[ 0 .. $#ranges - 1 ]) . " and $ranges[-1]";
}

# --- Output ----------------------------------------------------------------------------------------------------

# The table as KeyValues (the format etf2l-branding's catalog reads): looks sorted by key, styles in skin order.
sub renderTable($catalog) {
	my @lines = ('"BrandingMedals"', '{', kvLine(1, format => $TABLE_FORMAT), kvLine(1, generated => $catalog->{build}));
	push @lines, "\t\"paints\"", "\t{";
	foreach my $defindex (sort { $a <=> $b } keys $catalog->{paints}->%*) {
		my $names = $catalog->{paints}{$defindex};
		push @lines, "\t\t\"$defindex\"", "\t\t{", (map { kvLine(3, $_ => $names->{$_}) } grep { defined $names->{$_} } sort { $RESOURCE_ORDER{$a} <=> $RESOURCE_ORDER{$b} } keys $names->%*), "\t\t}";
	}
	push @lines, "\t}", "\t\"looks\"", "\t{";
	foreach my $look ($catalog->{looks}->@*) {
		my $correction = $look->{correction};
		push @lines, "\t\t\"$look->{key}\"", "\t\t{";
		push @lines, kvLine(3, model => $look->{model}),;
		push @lines, "\t\t\t\"categories\"", "\t\t\t{";
		foreach my $index (0 .. $look->{categories}->$#*) {
			my $category = $look->{categories}[$index];
			push @lines, "\t\t\t\t\"" . ($index + 1) . '"', "\t\t\t\t{", kvLine(5, league => $category->{league}), kvLine(5, competition => $category->{competition}), "\t\t\t\t}";
		}
		push @lines, "\t\t\t}";
		push @lines,
		  kvLine(3, bones       => $look->{bones}),
		  kvLine(3, height      => number($correction->{height})),
		  kvLine(3, rotation    => numbers($correction->{rotation})),
		  kvLine(3, center      => numbers($correction->{center})),
		  kvLine(3, bone_offset => numbers($correction->{boneOffset})),
		  kvLine(3, depth       => number($correction->{depth})),
		  kvLine(3, paintable   => $look->{paintable} ? 1 : 0);
		push @lines, "\t\t\t\"styles\"", "\t\t\t{";
		foreach my $group ($look->{groups}->@*) {
			foreach my $style ($group->{styles}->@*) {
				push @lines, "\t\t\t\t\"$style->{key}\"", "\t\t\t\t{";
				push @lines,
				  kvLine(5, skin    => $style->{skin}),
				  kvLine(5, label   => $style->{label}),
				  kvLine(5, group   => $group->{key}),
				  kvLine(5, entry   => $group->{entry}),
				  kvLine(5, team    => $style->{team}),
				  kvLine(5, awarded => $group->{awarded});
				push @lines, "\t\t\t\t}";
			}
		}
		push @lines, "\t\t\t}", "\t\t}";
	}
	push @lines, "\t}", '}';
	return Encode::encode('UTF-8', join("\n", @lines) . "\n");
}

sub kvLine($depth, $key, $value) {
	die "The value of $key has a double quote: $value\n" if $value =~ /"/;
	return ("\t" x $depth) . "\"$key\"\t\"$value\"";
}

# A number with a dot and at most four decimals, without trailing zeros.
sub number($value) {
	my $text = sprintf '%.4f', $value;
	$text =~ s/\.?0+\z// if $text =~ /\./;
	return $text eq '-0' ? '0' : $text;
}

sub numbers($values) {
	return join ' ', map { number($_) } $values->@*;
}

# What the run produced: counts, and the looks without a correction and why.
sub renderSummary($catalog, $output) {
	my @looks   = $catalog->{looks}->@*;
	my $entries = sum0(map { scalar $_->{groups}->@* } @looks);
	my $styles  = sum0(
		map {
			scalar map { $_->{styles}->@* }
			  $_->{groups}->@*
		} @looks
	);
	my $multiBone = grep { $_->{bones} > 1 } @looks;
	my $paintable = grep { $_->{paintable} } @looks;
	my %perLeague;
	$perLeague{$_}++ foreach map {
		uniq map { $_->{league} }
		  $_->{categories}->@*
	} @looks;
	my $shared   = grep { $_->{categories}->@* > 1 } @looks;
	my $listings = sum0(map { scalar $_->{categories}->@* } @looks);
	my @lines    = (
		"Wrote $output (TF2 build $catalog->{build})",
		scalar(keys $catalog->{paints}->%*) . ' paint cans, named in ' . join(
			', ',
			map {
				my $language = $_;
				"$language " . scalar(grep { defined $_->{$language} } values $catalog->{paints}->%*)
			} sort { $RESOURCE_ORDER{$a} <=> $RESOURCE_ORDER{$b} } keys %RESOURCE_ORDER
		),
		"$catalog->{itemCount} tournament medals, " . scalar(@looks) . " looks, $entries picker entries, $styles styles",
		"$multiBone looks spawn a model with more than one bone, $paintable take paint",
		"$shared looks are listed under more than one league or competition, $listings listings in all",
		'Looks per league (a shared look counts in each): ' . join(', ', map { "$_ $perLeague{$_}" } sort { $perLeague{$b} <=> $perLeague{$a} || $a cmp $b } keys %perLeague),
	);
	push @lines, 'Medals without a model (left out): ' . join(', ', $catalog->{modellessItems}->@*) if $catalog->{modellessItems}->@*;
	push @lines, scalar($catalog->{uncorrected}->@*) . ' looks without a correction (left out; the plugin shows them as worn):', map { "  $_->{key}: $_->{problem}" } $catalog->{uncorrected}->@*;
	return join("\n", @lines) . "\n";
}

__END__

=head1 NAME

medal-table.pl - write etf2l-branding's medal table from a TF2 install

=head1 SYNOPSIS

    etf2l-branding/tools/medal-table.pl                         # local client, the table in the repository
    etf2l-branding/tools/medal-table.pl --tf2 DIR --output FILE
    etf2l-branding/tools/medal-table.pl --rules FILE            # other category rules

=head1 DESCRIPTION

Reads C<tf/scripts/items/items_game.txt>, C<tf/steam.inf>, the game's texts in ten languages
(C<tf/resource/tf_english.txt>, C<tf_german.txt>, C<tf_polish.txt>, C<tf_spanish.txt>, C<tf_french.txt>,
C<tf_portuguese.txt>, C<tf_swedish.txt>, C<tf_italian.txt>, C<tf_russian.txt>, C<tf_finnish.txt>) and the models
and materials in C<tf2_misc_dir.vpk> and C<tf2_textures_dir.vpk>, and writes
C<etf2l-branding/configs/etf2l-branding-medals.cfg> (format 3, UTF-8):

=over

=item C<paints>

every paint can (prefab C<paint_can> or C<paint_can_team_color>) by item number, with its name under
SourceMod's language codes (C<en de pl es fr pt_p sv it ru fi>); a language whose file lacks the name is left out.

=item C<looks>

one entry per look (model set) of every item whose prefabs include C<tournament_medal>.

=back

A look spawns the first class model with one bone, else the first class model. Its correction is computed on the
model as worn: every bone the class's player model has takes the player's reference pose (bone merging), the
others follow their parent. There the medal faces forward and hangs about upright; the face normal is the plane
through the vertices of its flat back, the up axis the symmetry axis of its outline seen from the front. A best
fit rotation carries that frame to the pose the prop shows (frame 0 of its first sequence), which gives the
rotation, centre, depth and height. One-bone models keep their bone's translation apart (C<bone_offset>), as the
client scales it once and the rest twice.

Every medal gets a league and competition; a look is listed under each league and competition its medals have
(C<categories>, the one with the most medals first, the others sorted). Leagues, competitions and picker entry
labels come from the rules file next to the script
(C<medal-rules.txt>, its format is described at its head), the rest from the item names: periods from their end,
style labels from the words that tell the looks' skins apart, C<awarded> from the awards and periods of the items
that show a style, shortened to a menu line.

The output is sorted by look key, so a new run after a TF2 update gives a reviewable diff. The summary on
standard output counts the looks and names the looks left out for want of a correction, with the reason.

=cut
