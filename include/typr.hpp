/**
 * @file typr.hpp
 * @brief Umbrella header for the typr C++23 typing engine library.
 *
 * Include this single header for access to the complete C++23 API:
 * - @ref typr::Engine, @ref typr::EngineConfig, @ref typr::TestMode, @ref typr::StopOnError, @ref typr::ConfidenceMode
 * - @ref typr::Event, @ref typr::CallbackHandle, @ref typr::EngineState, @ref typr::FinishReason
 * - @ref typr::SnapshotView, @ref typr::Snapshot, @ref typr::Word, @ref typr::CharState, @ref typr::QuoteMeta
 * - @ref typr::SessionStats, @ref typr::CharStats, @ref typr::TimelineSample, @ref typr::KeyStat, @ref typr::SessionData
 * - @ref typr::TextNormalizer (@ref typr::normalizeText, @ref typr::tokenizeWords) & @ref typr::WordGenerator
 * - @ref typr::IContentProvider, @ref typr::ContentQuery, @ref typr::ContentMode
 * - @ref typr::IRepository, @ref typr::LogSink, @ref typr::LogLevel, @ref typr::IClock
 * - @ref typr::Error, @ref typr::ErrorCode, @ref typr::Result, @ref typr::Version
 */
#pragma once

#include <typr/clock.hpp>
#include <typr/content.hpp>
#include <typr/engine.hpp>
#include <typr/error.hpp>
#include <typr/event.hpp>
#include <typr/log.hpp>
#include <typr/repository.hpp>
#include <typr/snapshot.hpp>
#include <typr/stats.hpp>
#include <typr/text_pipeline.hpp>
#include <typr/utf8.hpp>
#include <typr/version.hpp>
