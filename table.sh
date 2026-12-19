#!/bin/bash

usage() {
    cat <<EOF
Usage: $0 [<cell_width> <cell_height> [rows] [cols]] [options]

Options:
  --config FILE         Read defaults from a key=value config file
  --cell-width N        Cell width (default: 1)
  --cell-height N       Cell height (default: 1)
  --rows N             Number of table rows
  --cols N             Number of table columns
  --style STYLE        unicode, ascii, or none (default: unicode)
  --align ALIGN        left, center, or right (default: left)
  --padding N          Spaces around cell contents (default: 0)
  --row-labels         Add numbered row labels
  --col-labels         Add lettered column labels
  --input FILE         Read tab-separated cell contents from FILE ('-' for stdin)
  --player FILE        Player's grid (tab-separated state codes)
  --enemy FILE         Enemy field grid (tab-separated state codes)
  --symbols STYLE      unicode or ascii state symbols (default: unicode)
  --color WHEN         auto, always, or never (default: auto)
  --colors-file FILE   Bash color helpers (default: ~/.bash_commands)
  --cursor SIDE:COORD  Blink on a cell, e.g. player:B4 or enemy:J10
  --cursor-glyph CHAR  Character to blink (default: >)
  -h, --help           Show this help

Game states: blank=water/unknown, S=ship, X=hit, o=miss, #=sunk.
Unicode symbols: · water/unknown, ■ ship, × hit, ○ miss, ▣ sunk.
Enemy S states are rendered as unknown.
Example: $0 1 1 10 10 --player player.tsv --enemy enemy.tsv --row-labels --col-labels
         $0 1 1 10 10 --player player.tsv --enemy enemy.tsv --cursor enemy:B4
Settings are applied in this order (later wins): built-in defaults, config
file, command-line options. The config file is --config FILE, otherwise
\$BATTLESHIPS_CONFIG, \$XDG_CONFIG_HOME/battleships/table.conf, or
./battleships.conf, whichever exists first.

Cell contents can also be piped through stdin in single-table mode.
EOF
}

fail() {
    printf 'Error: %s\n' "$1" >&2
    exit 2
}

is_positive_integer() {
    [[ $1 =~ ^[0-9]+$ ]] && ((10#$1 > 0))
}

if (($# == 1)) && [[ $1 == -h || $1 == --help ]]; then
    usage
    exit 0
fi

if (($# == 0)); then
    usage >&2
    exit 2
fi

rows=3
cols=3
config_file=
config_explicit=0
style=unicode
alignment=left
padding=0
row_labels=0
col_labels=0
input_file=
player_file=
enemy_file=
symbols=unicode
color_mode=auto
colors_file=${HOME}/.bash_commands
cursor_selection=
cursor_glyph='>'
cursor_glyph_set=0
positional_count=0

cell_width=1
cell_height=1
declare -A custom_symbols color_specs
color_specs=(
    [water]='DIM TURQUOISE'
    [ship]='BOLD BLUE'
    [hit]='BOLD RED'
    [miss]='BOLD BLUE'
    [sunk]='BOLD PURPLE'
)
cursor_blink=on

trim() {
    local text=$1
    text=${text#"${text%%[![:space:]]*}"}
    text=${text%"${text##*[![:space:]]}"}
    printf '%s' "$text"
}

# Reads a key=value file. Values are validated by the same checks used for
# command-line options later on; the file is parsed, never sourced.
load_config() {
    local file=$1 line key value lineno=0 state
    while IFS= read -r line || [[ -n $line ]]; do
        ((lineno += 1))
        line=$(trim "${line%$'\r'}")
        [[ -z $line || $line == \#* ]] && continue
        [[ $line == *=* ]] || fail "$file:$lineno: expected key=value"
        key=$(trim "${line%%=*}")
        value=$(trim "${line#*=}")
        if ((${#value} >= 2)) && [[ ( $value == \"*\" ) || ( $value == \'*\' ) ]]; then
            value=${value:1:${#value}-2}
        fi
        case $key in
            cell_width) cell_width=$value ;;
            cell_height) cell_height=$value ;;
            padding) padding=$value ;;
            align) alignment=$value ;;
            style) style=$value ;;
            symbols) symbols=$value ;;
            color) color_mode=$value ;;
            colors_file) colors_file=${value/#\~/$HOME} ;;
            cursor_glyph) cursor_glyph=$value ;;
            cursor_blink)
                [[ $value == on || $value == off ]] || fail "$file:$lineno: cursor_blink must be on or off"
                cursor_blink=$value
                ;;
            symbol_*)
                state=${key#symbol_}
                [[ -n ${color_specs[$state]+x} ]] || fail "$file:$lineno: unknown state '$state'"
                [[ ${#value} -eq 1 ]] || fail "$file:$lineno: $key must be a single character"
                custom_symbols[$state]=$value
                ;;
            color_*)
                state=${key#color_}
                [[ -n ${color_specs[$state]+x} ]] || fail "$file:$lineno: unknown state '$state'"
                [[ $value =~ ^[A-Za-z+]+[[:space:]]+[A-Za-z]+$ ]] || fail "$file:$lineno: $key must look like 'BOLD RED'"
                color_specs[$state]=$value
                ;;
            *) fail "$file:$lineno: unknown config key '$key'" ;;
        esac
    done <"$file"
}

# --config is found before the main parse so that command-line options win.
args=("$@")
for ((i = 0; i < ${#args[@]}; i++)); do
    if [[ ${args[i]} == --config ]]; then
        ((i + 1 < ${#args[@]})) || fail "--config requires a value"
        config_file=${args[i + 1]}
        config_explicit=1
    fi
done
if ((!config_explicit)); then
    for candidate in "${BATTLESHIPS_CONFIG:-}" \
        "${XDG_CONFIG_HOME:-$HOME/.config}/battleships/table.conf" \
        ./battleships.conf; do
        if [[ -n $candidate && -r $candidate ]]; then
            config_file=$candidate
            break
        fi
    done
fi
if [[ -n $config_file ]]; then
    [[ -r $config_file ]] || fail "cannot read config file: $config_file"
    load_config "$config_file"
fi

# Legacy form: <cell_width> <cell_height> as the first two positionals.
if (($# >= 2)) && [[ $1 != -* && $2 != -* ]]; then
    cell_width=$1
    cell_height=$2
    shift 2
fi

while (($#)); do
    case $1 in
        --config|--cell-width|--cell-height|--rows|--cols|--style|--align|--padding|--input|--player|--enemy|--symbols|--color|--colors-file|--cursor|--cursor-glyph)
            option=$1
            (($# >= 2)) || fail "$option requires a value"
            value=$2
            shift 2
            case $option in
                --config) ;; # already handled before parsing
            --cell-width) cell_width=$value ;;
            --cell-height) cell_height=$value ;;
            --rows) rows=$value ;;
                --cols) cols=$value ;;
                --style) style=$value ;;
                --align) alignment=$value ;;
                --padding) padding=$value ;;
                --input) input_file=$value ;;
                --player) player_file=$value ;;
                --enemy) enemy_file=$value ;;
                --symbols) symbols=$value ;;
                --color) color_mode=$value ;;
                --colors-file) colors_file=$value ;;
                --cursor) cursor_selection=$value ;;
                --cursor-glyph)
                    cursor_glyph=$value
                    cursor_glyph_set=1
                    ;;
            esac
            ;;
        --row-labels)
            row_labels=1
            shift
            ;;
        --col-labels)
            col_labels=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --*)
            fail "unknown option: $1"
            ;;
        *)
            ((positional_count += 1))
            case $positional_count in
                1) rows=$1 ;;
                2) cols=$1 ;;
                *) fail "unexpected argument: $1" ;;
            esac
            shift
            ;;
    esac
done

if ! is_positive_integer "$cell_width" || ! is_positive_integer "$cell_height"; then
    fail "cell_width and cell_height must be positive integers"
fi
cell_width=$((10#$cell_width))
cell_height=$((10#$cell_height))

if ! is_positive_integer "$rows" || ! is_positive_integer "$cols"; then
    fail "rows and cols must be positive integers"
fi
rows=$((10#$rows))
cols=$((10#$cols))
alphabet=ABCDEFGHIJKLMNOPQRSTUVWXYZ
if [[ ! $padding =~ ^[0-9]+$ ]]; then
    fail "padding must be a non-negative integer"
fi
padding=$((10#$padding))

case $style in
    unicode|ascii|none) ;;
    *) fail "style must be unicode, ascii, or none" ;;
esac
case $alignment in
    left|center|right) ;;
    *) fail "alignment must be left, center, or right" ;;
esac
case $symbols in
    unicode|ascii) ;;
    *) fail "symbols must be unicode or ascii" ;;
esac
case $color_mode in
    auto|always|never) ;;
    *) fail "color must be auto, always, or never" ;;
esac

game_mode=0
if [[ -n $player_file || -n $enemy_file ]]; then
    [[ -n $player_file && -n $enemy_file ]] || fail "--player and --enemy must be used together"
    [[ -z $input_file ]] || fail "--input cannot be combined with --player or --enemy"
    [[ $player_file != - || $enemy_file != - ]] || fail "only one game grid can be read from stdin"
    game_mode=1
fi

cursor_enabled=0
if [[ -n $cursor_selection ]]; then
    ((game_mode)) || fail "--cursor requires --player and --enemy"
    [[ $cursor_selection == *:* ]] || fail "--cursor must use SIDE:COORD format"
    cursor_side=${cursor_selection%%:*}
    cursor_coordinate=${cursor_selection#*:}
    case $cursor_side in
        player|enemy) ;;
        *) fail "cursor side must be player or enemy" ;;
    esac
    [[ $cursor_coordinate =~ ^([[:alpha:]]+)([0-9]+)$ ]] || fail "cursor coordinate must look like A1"
    coordinate_letters=${BASH_REMATCH[1]^^}
    coordinate_row=${BASH_REMATCH[2]}
    ((10#$coordinate_row > 0)) || fail "cursor row must be greater than zero"
    cursor_row=$((10#$coordinate_row - 1))
    cursor_column_number=0
    for ((coordinate_index = 0; coordinate_index < ${#coordinate_letters}; coordinate_index++)); do
        coordinate_letter=${coordinate_letters:coordinate_index:1}
        letter_prefix=${alphabet%%"$coordinate_letter"*}
        ((${#letter_prefix} < ${#alphabet})) || fail "cursor coordinate contains an invalid column"
        cursor_column_number=$((cursor_column_number * 26 + ${#letter_prefix} + 1))
    done
    cursor_col=$((cursor_column_number - 1))
    ((cursor_row < rows)) || fail "cursor row is outside the table"
    ((cursor_col < cols)) || fail "cursor column is outside the table"
    [[ ${#cursor_glyph} -eq 1 && ! $cursor_glyph =~ [[:space:]] ]] || fail "cursor glyph must be one non-space character"
    cursor_enabled=1
elif ((cursor_glyph_set)); then
    fail "--cursor-glyph requires --cursor"
fi

if [[ $color_mode != auto ]] && ((!game_mode)); then
    fail "--color applies only when --player and --enemy are used"
fi

color_enabled=0
if ((game_mode)) && [[ $color_mode == always || ( $color_mode == auto && -t 1 && -r $colors_file ) ]]; then
    [[ -r $colors_file ]] || fail "cannot read color helper file: $colors_file"
    source "$colors_file" || fail "could not load color helper file: $colors_file"
    declare -F get_ansi_color >/dev/null || fail "color helper file does not define get_ansi_color"
    color_enabled=1
fi

declare -A state_colors
reset_color=
cursor_color=
if ((color_enabled)); then
    for category in "${!color_specs[@]}"; do
        read -r color_style color_name <<<"${color_specs[$category]}"
        state_colors[$category]=$(get_ansi_color "$color_style" "$color_name" '') ||
            fail "could not create $category color"
    done
    reset_color=$(get_ansi_color RESET '' '') || fail "could not create reset style"
    if ((cursor_enabled)); then
        cursor_color=$(get_ansi_color "$([[ $cursor_blink == on ]] && echo 'BLINK+BOLD' || echo BOLD)" ORANGE '') || fail "could not create blinking cursor style"
    fi
fi

declare -A symbol_map
if [[ $symbols == unicode ]]; then
    symbol_map=([water]=· [ship]=■ [hit]=× [miss]=○ [sunk]=▣)
else
    symbol_map=([water]=. [ship]=S [hit]=X [miss]=o [sunk]='#')
fi
for category in "${!custom_symbols[@]}"; do
    symbol_map[$category]=${custom_symbols[$category]}
done

declare -a cells player_cells enemy_cells

load_grid() {
    local source=$1
    local target_name=$2
    local row=0 line remainder input_col value
    local input_fd
    local -n target_cells=$target_name

    if [[ $source == - ]]; then
        input_fd=0
    else
        exec {input_fd}<"$source" || fail "cannot read input file: $source"
    fi

    while IFS= read -r line <&"$input_fd" || [[ -n $line ]]; do
        line=${line%$'\r'}
        ((row < rows)) || fail "$source has more rows than the table"

        parsed_cells=()
        remainder=$line
        while [[ $remainder == *$'\t'* ]]; do
            parsed_cells+=("${remainder%%$'\t'*}")
            remainder=${remainder#*$'\t'}
        done
        parsed_cells+=("$remainder")

        ((${#parsed_cells[@]} <= cols)) || fail "$source row $((row + 1)) has more cells than the table"
        for ((input_col = 0; input_col < ${#parsed_cells[@]}; input_col++)); do
            value=${parsed_cells[input_col]}
            case $value in
                ''|' '|S|X|o|'#') ;;
                *) fail "$source row $((row + 1)), column $((input_col + 1)): unsupported state '$value'" ;;
            esac
            target_cells[$((row * cols + input_col))]=$value
        done
        ((row += 1))
    done

    if ((input_fd != 0)); then
        exec {input_fd}<&-
    fi
}

if ((game_mode)); then
    load_grid "$player_file" player_cells
    load_grid "$enemy_file" enemy_cells
    cells=("${player_cells[@]}")
else
    if [[ -n $input_file ]]; then
        if [[ $input_file == - ]]; then
            input_fd=0
        else
            exec {input_fd}<"$input_file" || fail "cannot read input file: $input_file"
        fi
    elif [[ ! -t 0 ]]; then
        input_fd=0
    else
        input_fd=
    fi

    if [[ -n $input_fd ]]; then
        input_row=0
        while IFS= read -r line <&"$input_fd" || [[ -n $line ]]; do
            line=${line%$'\r'}
            ((input_row < rows)) || fail "input has more rows than the table"

            parsed_cells=()
            remainder=$line
            while [[ $remainder == *$'\t'* ]]; do
                parsed_cells+=("${remainder%%$'\t'*}")
                remainder=${remainder#*$'\t'}
            done
            parsed_cells+=("$remainder")

            ((${#parsed_cells[@]} <= cols)) || fail "input row $((input_row + 1)) has more cells than the table"
            for ((input_col = 0; input_col < ${#parsed_cells[@]}; input_col++)); do
                cells[$((input_row * cols + input_col))]=${parsed_cells[input_col]}
            done
            ((input_row += 1))
        done
    fi
fi

declare -a widths
visual_cols=$cols
((row_labels)) && ((visual_cols += 1))
for ((col = 0; col < visual_cols; col++)); do
    widths[col]=$cell_width
done

for ((row = 0; row < rows; row++)); do
    for ((col = 0; col < cols; col++)); do
        text=${cells[$((row * cols + col))]}
        required_width=$((${#text} + 2 * padding))
        visual_col=$col
        ((row_labels)) && ((visual_col += 1))
        ((required_width > widths[visual_col])) && widths[visual_col]=$required_width
    done
done

if ((row_labels)); then
    label_width=${#rows}
    ((label_width < cell_width)) && label_width=$cell_width
    widths[0]=$((label_width + 2 * padding))
fi

column_label() {
    local number=$(( $1 + 1 ))
    local label=
    while ((number > 0)); do
        local remainder=$(((number - 1) % 26))
        label="${alphabet:remainder:1}${label}"
        number=$(((number - 1) / 26))
    done
    printf '%s' "$label"
}

set_game_cell() {
    local side=$1
    local state=$2
    local category

    case $state in
        ''|' ') category=water ;;
        S)
            if [[ $side == enemy ]]; then
                category=water
            else
                category=ship
            fi
            ;;
        X) category=hit ;;
        o) category=miss ;;
        '#') category=sunk ;;
        *) fail "unsupported game state: '$state'" ;;
    esac

    text=${symbol_map[$category]}
    cell_color=${state_colors[$category]-}
}

if ((col_labels)); then
    for ((col = 0; col < cols; col++)); do
        text=$(column_label "$col")
        visual_col=$col
        ((row_labels)) && ((visual_col += 1))
        required_width=$((${#text} + 2 * padding))
        ((required_width > widths[visual_col])) && widths[visual_col]=$required_width
    done
fi

format_cell() {
    local text=$1
    local width=$2
    local color=${3-}
    local content_width=$((width - 2 * padding))
    local text_width=${#text}
    local spare=$((content_width - text_width))
    local before=0
    local after=$spare

    case $alignment in
        right) before=$spare; after=0 ;;
        center)
            before=$((spare / 2))
            after=$((spare - before))
            ;;
    esac

    printf '%*s' "$padding" ''
    printf '%*s' "$before" ''
    if [[ -n $color ]]; then
        printf '%s%s%s' "$color" "$text" "$reset_color"
    else
        printf '%s' "$text"
    fi
    printf '%*s' "$after" ''
    printf '%*s' "$padding" ''
}

draw_border() {
    local kind=$1
    local left right junction horizontal

    case $style in
        unicode)
            horizontal=═
            case $kind in
                top) left=╔; right=╗; junction=╦ ;;
                middle) left=╠; right=╣; junction=╬ ;;
                bottom) left=╚; right=╝; junction=╩ ;;
            esac
            ;;
        ascii)
            horizontal=-
            left=+
            right=+
            junction=+
            ;;
        none) return ;;
    esac

    printf '%s' "$left"
    for ((col = 0; col < visual_cols; col++)); do
        for ((i = 0; i < widths[col]; i++)); do
            printf '%s' "$horizontal"
        done
        ((col < visual_cols - 1)) && printf '%s' "$junction"
    done
    printf '%s\n' "$right"
}

draw_content_row() {
    local row=$1
    local header=$2
    local text visual_col data_col cell_color
    local vertical=' '

    case $style in
        unicode) vertical=║ ;;
        ascii) vertical='|' ;;
    esac

    [[ $style != none ]] && printf '%s' "$vertical"
    for ((visual_col = 0; visual_col < visual_cols; visual_col++)); do
        if ((row_labels && visual_col == 0)); then
            if ((header == 0)); then
                text=$((row + 1))
            else
                text=
            fi
        elif ((header == 1)); then
            data_col=$visual_col
            ((row_labels)) && ((data_col -= 1))
            text=$(column_label "$data_col")
        elif ((header == 2)); then
            text=
        else
            data_col=$visual_col
            ((row_labels)) && ((data_col -= 1))
            text=${active_cells[$((row * cols + data_col))]}
            if ((game_mode)); then
                set_game_cell "$active_board" "$text"
                if ((cursor_enabled)) && [[ $active_board == "$cursor_side" ]] &&
                    ((row == cursor_row && data_col == cursor_col)); then
                    text=$cursor_glyph
                    cell_color=$cursor_color
                fi
            fi
        fi

        format_cell "$text" "${widths[visual_col]}" "$cell_color"
        if ((visual_col < visual_cols - 1)); then
            printf '%s' "$vertical"
        fi
    done
    [[ $style != none ]] && printf '%s' "$vertical"
    printf '\n'
}

render_table() {
    local target_name=$1
    active_board=$2
    local -n active_cells=$target_name

    draw_border top
    if ((col_labels)); then
        draw_content_row 0 1
        draw_border middle
    fi

    for ((row = 0; row < rows; row++)); do
        for ((line = 0; line < cell_height; line++)); do
            if ((line == 0)); then
                draw_content_row "$row" 0
            else
                draw_content_row "$row" 2
            fi
        done
        if ((row < rows - 1)); then
            draw_border middle
        fi
    done
    draw_border bottom
}

if ((game_mode)); then
    declare -a player_lines enemy_lines
    mapfile -t player_lines < <(render_table player_cells player)
    mapfile -t enemy_lines < <(render_table enemy_cells enemy)
    # printf "PLAYER'S BOARD  |  ENEMY FIELD\n"
    for ((line = 0; line < ${#player_lines[@]}; line++)); do
        printf '%s  %s\n' "${player_lines[line]}" "${enemy_lines[line]}"
    done
else
    render_table cells single
fi
