/*
 * CHOpt - Star Power optimiser for Clone Hero
 * Copyright (C) 2023, 2024, 2025, 2026 Raymond Wright
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <filesystem>
#include <set>
#include <string_view>

#include <QFile>
#include <QString>

#include <sightread/chartparser.hpp>
#include <sightread/metadata.hpp>
#include <sightread/midiparser.hpp>

#include "songfile.hpp"

namespace {
std::set<SightRead::Instrument> permitted_instruments(Game game)
{
    switch (game) {
    case Game::CloneHero:
        return {SightRead::Instrument::Guitar,
                SightRead::Instrument::GuitarCoop,
                SightRead::Instrument::Bass,
                SightRead::Instrument::Rhythm,
                SightRead::Instrument::Keys,
                SightRead::Instrument::GHLGuitar,
                SightRead::Instrument::GHLBass,
                SightRead::Instrument::GHLRhythm,
                SightRead::Instrument::GHLGuitarCoop,
                SightRead::Instrument::GHLKeys,
                SightRead::Instrument::Drums};
    case Game::Yarg:
        return {SightRead::Instrument::Guitar,
                SightRead::Instrument::GuitarCoop,
                SightRead::Instrument::Bass,
                SightRead::Instrument::Rhythm,
                SightRead::Instrument::Keys,
                SightRead::Instrument::GHLGuitar,
                SightRead::Instrument::GHLBass,
                SightRead::Instrument::GHLRhythm,
                SightRead::Instrument::GHLGuitarCoop,
                SightRead::Instrument::Drums};
    case Game::FortniteFestival:
        return {SightRead::Instrument::FortniteGuitar,
                SightRead::Instrument::FortniteBass,
                SightRead::Instrument::FortniteDrums,
                SightRead::Instrument::FortniteVocals,
                SightRead::Instrument::FortniteProGuitar,
                SightRead::Instrument::FortniteProBass};
    case Game::GuitarHeroOne:
    case Game::GuitarHeroThree:
    case Game::GuitarHeroAerosmith:
        return {SightRead::Instrument::Guitar};
    case Game::GuitarHeroTwo:
        return {SightRead::Instrument::Guitar, SightRead::Instrument::Bass,
                SightRead::Instrument::Rhythm};
    case Game::RockBand:
        return {SightRead::Instrument::Guitar, SightRead::Instrument::Bass};
    case Game::RockBandThree:
        return {SightRead::Instrument::Guitar, SightRead::Instrument::Bass,
                SightRead::Instrument::Keys, SightRead::Instrument::Drums};
    default:
        throw std::invalid_argument("Invalid Game");
    }
}

SightRead::SoloParsingBehaviour solo_parsing_behaviour(Game game)
{
    switch (game) {
    case Game::CloneHero:
        return SightRead::SoloParsingBehaviour::PreferLaterStarts;
    case Game::RockBand:
    case Game::RockBandThree:
    case Game::Yarg:
        return SightRead::SoloParsingBehaviour::PreferEarlierStarts;
    case Game::FortniteFestival:
    case Game::GuitarHeroOne:
    case Game::GuitarHeroTwo:
    case Game::GuitarHeroThree:
        return SightRead::SoloParsingBehaviour::NoSolos;
    default:
        throw std::invalid_argument("Invalid Game");
    }
}

bool parse_solos(Game game)
{
    return solo_parsing_behaviour(game)
        != SightRead::SoloParsingBehaviour::NoSolos;
}

bool allow_open_chords(Game game)
{
    return game == Game::CloneHero || game == Game::Yarg;
}

bool use_sustain_cutoff_threshold(Game game)
{
    return game == Game::CloneHero || game == Game::Yarg;
}

bool normalise_disjoint_sustains(Game game)
{
    return game == Game::GuitarHeroOne || game == Game::GuitarHeroTwo;
}

bool consecutive_note_ons_cancel(Game game)
{
    return game == Game::GuitarHeroOne || game == Game::GuitarHeroTwo;
}

bool parse_per_difficulty_sp(Game game)
{
    return game == Game::GuitarHeroOne || game == Game::GuitarHeroTwo;
}

bool snap_chords(Game game)
{
    switch (game) {
    case Game::GuitarHeroOne:
    case Game::GuitarHeroTwo:
    case Game::RockBand:
    case Game::RockBandThree:
        return true;
    case Game::CloneHero:
    case Game::FortniteFestival:
    case Game::GuitarHeroThree:
    case Game::GuitarHeroAerosmith:
    case Game::Yarg:
        return false;
    default:
        throw std::invalid_argument("Invalid Game");
    }
}

SightRead::ParserOptions parser_options(Game game)
{
    return {
        .permitted_instruments = permitted_instruments(game),
        .allow_open_chords = allow_open_chords(game),
        .chart_solo_parsing_behaviour = solo_parsing_behaviour(game),
        .midi_permit_solos = parse_solos(game),
        .midi_use_sustain_cutoff_threshold = use_sustain_cutoff_threshold(game),
        .midi_normalise_disjoint_sustains = normalise_disjoint_sustains(game),
        .midi_consecutive_note_ons_cancel = consecutive_note_ons_cancel(game),
        .midi_parse_per_difficulty_sp = parse_per_difficulty_sp(game),
        .midi_snap_chords = snap_chords(game)};
}
}

SongFile::SongFile(const std::string& filename)
{
    std::string ini_file;
    const std::filesystem::path song_path {filename};
    const auto song_directory = song_path.parent_path();
    const auto ini_path = song_directory / "song.ini";
    QFile ini {QString::fromStdString(ini_path.string())};
    if (ini.open(QIODevice::ReadOnly)) {
        ini_file = ini.readAll().toStdString();
    }
    m_metadata = SightRead::parse_ini(ini_file);

    if (filename.ends_with(".chart")) {
        m_file_type = FileType::Chart;
    } else if (filename.ends_with(".mid")) {
        m_file_type = FileType::Midi;
    } else if (filename.ends_with(".mid.qb.xen")) {
        m_file_type = FileType::QbMidi;
        m_console = SightRead::Console::PC;
    } else if (filename.ends_with(".mid.qb.PS3")) {
        m_file_type = FileType::QbMidi;
        m_console = SightRead::Console::PS3;
    } else if (filename.ends_with(".mid.qb.ps2")) {
        m_file_type = FileType::QbMidi;
        m_console = SightRead::Console::PS2;
    } else if (filename.ends_with(".mid.qb.ngc")) {
        m_file_type = FileType::QbMidi;
        m_console = SightRead::Console::Wii;
    } else {
        throw std::invalid_argument("file should be .chart, .mid or .mid.qb.*");
    }

    QFile chart {QString::fromStdString(filename)};
    if (!chart.open(QIODevice::ReadOnly)) {
        throw std::invalid_argument("File did not open");
    }
    const auto chart_buffer = chart.readAll();
    m_loaded_file = std::vector<std::uint8_t> {chart_buffer.cbegin(),
                                               chart_buffer.cend()};

    const auto filename_with_ext = song_path.filename().string();
    const auto first_period_pos = filename_with_ext.find_first_of('.');
    m_file_song_name = filename_with_ext.substr(0, first_period_pos);
}

SightRead::Song SongFile::load_song(Game game) const
{
    switch (m_file_type) {
    case FileType::Chart: {
        const std::string_view chart {
            reinterpret_cast<const char*>(m_loaded_file.data()), // NOLINT
            m_loaded_file.size()};
        const SightRead::ChartParser parser {m_metadata, parser_options(game)};
        return parser.parse(chart);
    }
    case FileType::Midi: {
        const std::span<const std::uint8_t> midi_buffer {m_loaded_file.data(),
                                                         m_loaded_file.size()};
        const SightRead::MidiParser parser {m_metadata, parser_options(game)};
        return parser.parse(midi_buffer);
    }
    case FileType::QbMidi: {
        const std::span<const std::uint8_t> qb_midi_buffer {
            m_loaded_file.data(), m_loaded_file.size()};
        if (!m_console.has_value()) {
            throw std::runtime_error("No console with .mid.qb");
        }
        const SightRead::QbMidiParser parser {m_metadata, m_file_song_name,
                                              *m_console};
        return parser.parse(qb_midi_buffer);
    }
    }
    throw std::runtime_error("Invalid file type");
}
