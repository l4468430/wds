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

#ifndef LEARNING_MODE_H
#define LEARNING_MODE_H

#include <string>
#include <vector>
#include <memory>
#include <fstream>
#include <chrono>

namespace wds {

/**
 * Learning Mode - 学习模式
 * 
 * Captures and analyzes RTSP messages exchanged during WFD sessions
 * for debugging, protocol analysis, and learning purposes.
 */
class LearningMode {
public:
    enum MessageDirection {
        SENT,      // Message sent by this peer
        RECEIVED   // Message received from peer
    };

    struct MessageRecord {
        std::chrono::system_clock::time_point timestamp;
        MessageDirection direction;
        std::string raw_message;
        std::string peer_address;
        int cseq;
        std::string method;  // RTSP method (OPTIONS, SETUP, PLAY, etc.)
        int status_code;     // For replies
        bool is_request;
    };

    LearningMode();
    ~LearningMode();

    /**
     * Enable learning mode with optional output file
     * @param output_file Path to save captured messages (empty = stdout only)
     * @param peer_address Address of the peer for this session
     */
    void Enable(const std::string& output_file = "", 
                const std::string& peer_address = "");

    /**
     * Disable learning mode
     */
    void Disable();

    /**
     * Check if learning mode is enabled
     */
    bool IsEnabled() const { return enabled_; }

    /**
     * Record a sent RTSP message
     */
    void RecordSentMessage(const std::string& message, 
                          const std::string& peer_address = "");

    /**
     * Record a received RTSP message
     */
    void RecordReceivedMessage(const std::string& message,
                              const std::string& peer_address = "");

    /**
     * Get all recorded messages
     */
    const std::vector<MessageRecord>& GetMessages() const { return messages_; }

    /**
     * Generate analysis report
     */
    std::string GenerateReport() const;

    /**
     * Save captured messages to file
     */
    void SaveToFile(const std::string& filename) const;

    /**
     * Clear all recorded messages
     */
    void Clear();

private:
    void RecordMessage(const std::string& message, 
                      MessageDirection direction,
                      const std::string& peer_address);
    
    MessageRecord ParseMessage(const std::string& message,
                              MessageDirection direction,
                              const std::string& peer_address) const;
    
    int ExtractCSeq(const std::string& message) const;
    std::string ExtractMethod(const std::string& message) const;
    int ExtractStatusCode(const std::string& message) const;
    bool IsRequest(const std::string& message) const;

    bool enabled_;
    std::vector<MessageRecord> messages_;
    std::string output_file_;
    std::string peer_address_;
    std::unique_ptr<std::ofstream> file_stream_;
    std::chrono::system_clock::time_point session_start_time_;
};

} // namespace wds

#endif // LEARNING_MODE_H
