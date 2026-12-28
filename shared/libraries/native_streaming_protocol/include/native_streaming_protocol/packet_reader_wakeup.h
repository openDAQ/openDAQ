/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once
#include <native_streaming_protocol/native_streaming_protocol.h>

#include <chrono>
#include <condition_variable>
#include <mutex>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL

// A single reader drains all its queues. Keep one notification even if it arrives while the reader is draining.
class PacketReaderWakeup
{
public:
    void notify()
    {
        {
            std::scoped_lock lock(mutex);
            if (pending)
                return;
            pending = true;
        }
        cv.notify_one();
    }

    void waitFor(std::chrono::milliseconds timeout)
    {
        std::unique_lock lock(mutex);
        cv.wait_for(lock, timeout, [this] { return pending; });
        pending = false;
    }

private:
    std::mutex mutex;
    std::condition_variable cv;
    bool pending = false;
};

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL
