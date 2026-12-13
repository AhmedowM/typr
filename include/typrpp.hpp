/** @file typrpp.hpp
 *  @brief Umbrella header for the typrpp library.
 *
 *  Include this single header to gain access to all public types:
 *    - typrpp::Engine, typrpp::EngineMode, typrpp::SessionStats
 *    - typrpp::ContentProvider, typrpp::ContentMode, typrpp::ContentChunk
 *    - typrpp::Repository, typrpp::SessionData
 *    - typrpp::Logger, typrpp::LogLevel
 *    - typrpp::Error, typrpp::ErrorCode, typrpp::CallbackHandle
 *    - typrpp::Snapshot, typrpp::EngineState, typrpp::StopCause */
#pragma once

#include <typrpp/error.hpp>
#include <typrpp/logger.hpp>
#include <typrpp/stats.hpp>
#include <typrpp/content.hpp>
#include <typrpp/snapshot.hpp>
#include <typrpp/version.hpp>
#include <typrpp/repository.hpp>
#include <typrpp/engine.hpp>
