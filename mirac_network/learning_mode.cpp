/*
 * This file is part of Wireless Display Software for Linux OS
 *
 * Copyright (C) 2014 Intel Corporation.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301 USA
 */

#include "learning_mode.h"
#include "mirac-glib-logging.hpp"

#include <sstream>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <map>

namespace wds {

LearningMode::LearningMode()
    : enabled_(false)
    , session_start_time_(std::chrono::system_clock::now())
{
}

LearningMode::~LearningMode() {
    Disable();
}

void LearningMode::Enable(const std::string& output_file,
                         const std::string& peer_address) {
    if (enabled_) {
        WDS_WARNING("Learning mode is already enabled");
        return;
    }

    enabled_ = true;
    peer_address_ = peer_address;
    output_file_ = output_file;
    session_start_time_ = std::chrono::system_clock::now();
    messages_.clear();

    if (!output_file.empty()) {
        file_stream_.reset(new std::ofstream(output_file, std::ios::app));
        if (!file_stream_->is_open()) {
            WDS_ERROR("Failed to open learning mode output file: %s", 
                     output_file.c_str());
            file_stream_.reset();
        } else {
            // Write header
            auto now = std::chrono::system_clock::now();
            auto time_t = std::chrono::system_clock::to_time_t(now);
            *file_stream_ << "\n"
                         << "========================================\n"
                         << "WFD Learning Mode Session\n"
                         << "Started: " << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S") << "\n";
            if (!peer_address.empty()) {
                *file_stream_ << "Peer: " << peer_address << "\n";
            }
            *file_stream_ << "========================================\n";
        }
    }

    WDS_LOG("Learning mode enabled%s", 
           output_file.empty() ? "" : (" (output: " + output_file + ")").c_str());
}

void LearningMode::Disable() {
    if (!enabled_) {
        return;
    }

    if (file_stream_ && file_stream_->is_open()) {
        // Write footer and summary
        *file_stream_ << "\n========================================\n";
        *file_stream_ << "Session Summary:\n";
        *file_stream_ << "Total messages: " << messages_.size() << "\n";
        
        auto end_time = std::chrono::system_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(
            end_time - session_start_time_).count();
        *file_stream_ << "Duration: " << duration << " seconds\n";
        *file_stream_ << "========================================\n";
        
        file_stream_->close();
        file_stream_.reset();
    }

    enabled_ = false;
    WDS_LOG("Learning mode disabled");
}

void LearningMode::RecordSentMessage(const std::string& message,
                                     const std::string& peer_address) {
    if (!enabled_) {
        return;
    }

    RecordMessage(message, SENT, peer_address);
}

void LearningMode::RecordReceivedMessage(const std::string& message,
                                        const std::string& peer_address) {
    if (!enabled_) {
        return;
    }

    RecordMessage(message, RECEIVED, peer_address);
}

void LearningMode::RecordMessage(const std::string& message,
                                 MessageDirection direction,
                                 const std::string& peer_address) {
    if (message.empty()) {
        return;
    }

    MessageRecord record = ParseMessage(message, direction, 
                                       peer_address.empty() ? peer_address_ : peer_address);
    messages_.push_back(record);

    // Write to file if enabled
    if (file_stream_ && file_stream_->is_open()) {
        auto time_t = std::chrono::system_clock::to_time_t(record.timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            record.timestamp.time_since_epoch()) % 1000;

        *file_stream_ << "\n[" << std::put_time(std::localtime(&time_t), "%H:%M:%S")
                     << "." << std::setfill('0') << std::setw(3) << ms.count() << "] "
                     << (direction == SENT ? ">>> SENT" : "<<< RECEIVED") << "\n";
        if (!record.peer_address.empty()) {
            *file_stream_ << "Peer: " << record.peer_address << "\n";
        }
        *file_stream_ << record.raw_message << "\n";
        file_stream_->flush();
    }

    // Also log to console
    WDS_VLOG("Learning Mode: %s %s message (CSeq: %d)",
            direction == SENT ? "Sent" : "Received",
            record.is_request ? record.method.c_str() : "Reply",
            record.cseq);
}

LearningMode::MessageRecord LearningMode::ParseMessage(
    const std::string& message,
    MessageDirection direction,
    const std::string& peer_address) const {
    
    MessageRecord record;
    record.timestamp = std::chrono::system_clock::now();
    record.direction = direction;
    record.raw_message = message;
    record.peer_address = peer_address;
    record.cseq = ExtractCSeq(message);
    record.method = ExtractMethod(message);
    record.status_code = ExtractStatusCode(message);
    record.is_request = IsRequest(message);

    return record;
}

int LearningMode::ExtractCSeq(const std::string& message) const {
    std::string upper_msg = message;
    std::transform(upper_msg.begin(), upper_msg.end(), upper_msg.begin(), ::toupper);
    
    size_t pos = upper_msg.find("CSEQ:");
    if (pos == std::string::npos) {
        pos = upper_msg.find("CSEQ:");
    }
    if (pos != std::string::npos) {
        pos += 5; // Skip "CSeq:"
        while (pos < upper_msg.length() && (upper_msg[pos] == ' ' || upper_msg[pos] == '\t')) {
            pos++;
        }
        if (pos < upper_msg.length()) {
            return std::stoi(upper_msg.substr(pos));
        }
    }
    return -1;
}

std::string LearningMode::ExtractMethod(const std::string& message) const {
    // Extract RTSP method (first word of request line)
    size_t first_space = message.find(' ');
    if (first_space != std::string::npos) {
        std::string method = message.substr(0, first_space);
        // Common RTSP methods
        if (method == "OPTIONS" || method == "DESCRIBE" || method == "SETUP" ||
            method == "PLAY" || method == "PAUSE" || method == "TEARDOWN" ||
            method == "GET_PARAMETER" || method == "SET_PARAMETER") {
            return method;
        }
    }
    
    // For replies, try to extract from status line
    size_t rtsp_pos = message.find("RTSP/");
    if (rtsp_pos != std::string::npos) {
        // This is a reply, return empty or "REPLY"
        return "REPLY";
    }
    
    return "";
}

int LearningMode::ExtractStatusCode(const std::string& message) const {
    size_t rtsp_pos = message.find("RTSP/");
    if (rtsp_pos != std::string::npos) {
        size_t code_start = rtsp_pos;
        while (code_start < message.length() && 
               (message[code_start] < '0' || message[code_start] > '9')) {
            code_start++;
        }
        if (code_start < message.length()) {
            try {
                return std::stoi(message.substr(code_start));
            } catch (...) {
                return -1;
            }
        }
    }
    return -1;
}

bool LearningMode::IsRequest(const std::string& message) const {
    // RTSP requests start with method names, replies start with "RTSP/"
    return message.find("RTSP/") != 0;
}

std::string LearningMode::GenerateReport() const {
    std::ostringstream report;
    
    report << "\n========================================\n";
    report << "WFD Learning Mode Analysis Report\n";
    report << "========================================\n\n";
    
    report << "Session Statistics:\n";
    report << "  Total messages: " << messages_.size() << "\n";
    
    if (!messages_.empty()) {
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(
            messages_.back().timestamp - messages_.front().timestamp).count();
        report << "  Session duration: " << duration << " seconds\n";
    }
    
    // Count by direction
    int sent_count = 0, received_count = 0;
    for (const auto& msg : messages_) {
        if (msg.direction == SENT) sent_count++;
        else received_count++;
    }
    report << "  Messages sent: " << sent_count << "\n";
    report << "  Messages received: " << received_count << "\n\n";
    
    // Count by method
    std::map<std::string, int> method_counts;
    for (const auto& msg : messages_) {
        if (!msg.method.empty()) {
            method_counts[msg.method]++;
        }
    }
    
    if (!method_counts.empty()) {
        report << "Message Types:\n";
        for (const auto& pair : method_counts) {
            report << "  " << pair.first << ": " << pair.second << "\n";
        }
        report << "\n";
    }
    
    // Message timeline
    report << "Message Timeline:\n";
    for (size_t i = 0; i < messages_.size(); ++i) {
        const auto& msg = messages_[i];
        auto time_t = std::chrono::system_clock::to_time_t(msg.timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            msg.timestamp.time_since_epoch()) % 1000;
        
        report << "  [" << std::setfill('0') << std::setw(3) << (i + 1) << "] "
               << std::put_time(std::localtime(&time_t), "%H:%M:%S")
               << "." << std::setfill('0') << std::setw(3) << ms.count() << " "
               << (msg.direction == SENT ? ">>>" : "<<<") << " ";
        
        if (msg.is_request) {
            report << msg.method;
        } else {
            report << "REPLY " << msg.status_code;
        }
        
        if (msg.cseq >= 0) {
            report << " (CSeq: " << msg.cseq << ")";
        }
        report << "\n";
    }
    
    report << "\n========================================\n";
    
    return report.str();
}

void LearningMode::SaveToFile(const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        WDS_ERROR("Failed to open file for saving: %s", filename.c_str());
        return;
    }
    
    file << GenerateReport() << "\n\n";
    file << "Raw Messages:\n";
    file << "========================================\n";
    
    for (size_t i = 0; i < messages_.size(); ++i) {
        const auto& msg = messages_[i];
        auto time_t = std::chrono::system_clock::to_time_t(msg.timestamp);
        
        file << "\n[" << (i + 1) << "] "
             << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S") << " "
             << (msg.direction == SENT ? ">>> SENT" : "<<< RECEIVED") << "\n";
        file << msg.raw_message << "\n";
    }
    
    file.close();
    WDS_LOG("Learning mode data saved to: %s", filename.c_str());
}

void LearningMode::Clear() {
    messages_.clear();
    WDS_LOG("Learning mode data cleared");
}

} // namespace wds
