/**
 * @file typr.hpp
 * @brief Umbrella header for the typr C++23 typing engine library.
 *
 * Include this single header for access to the complete C++23 API:
 * - @ref typr::Engine, @ref typr::EngineConfig, @ref typr::EngineMode, @ref typr::TimerStart
 * - @ref typr::Event, @ref typr::CallbackHandle, @ref typr::EngineState, @ref typr::StopCause
 * - @ref typr::SnapshotView, @ref typr::Snapshot, @ref typr::SessionStats, @ref typr::SessionData
 * - @ref typr::IContentProvider, @ref typr::ContentQuery, @ref typr::ContentMode
 * - @ref typr::IRepository, @ref typr::ILogger, @ref typr::Logger, @ref typr::IClock
 * - @ref typr::Error, @ref typr::ErrorCode, @ref typr::Result, @ref typr::Version
 */
#pragma once

#include <typr/clock.hpp>
#include <typr/content.hpp>
#include <typr/engine.hpp>
#include <typr/error.hpp>
#include <typr/event.hpp>
#include <typr/format.hpp>
#include <typr/logger.hpp>
#include <typr/repository.hpp>
#include <typr/snapshot.hpp>
#include <typr/stats.hpp>
#include <typr/utf8.hpp>
#include <typr/version.hpp>
