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
#include <coretypes/common.h>

BEGIN_NAMESPACE_OPENDAQ

// Marks what this thread does as done for a remote client. A thread started meanwhile has to be marked on its own.
class PUBLIC_EXPORT RemoteOperationScope
{
public:
    explicit RemoteOperationScope(bool remote = true);
    ~RemoteOperationScope();

    RemoteOperationScope(const RemoteOperationScope&) = delete;
    RemoteOperationScope& operator=(const RemoteOperationScope&) = delete;

    static bool IsRemote();

private:
    const bool outerRemote;
};

END_NAMESPACE_OPENDAQ
