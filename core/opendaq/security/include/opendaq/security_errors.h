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
#include <coretypes/errors.h>

/*!
 * @ingroup opendaq_errors_group
 * @addtogroup opendaq_errors_macros Error Code Macros
 * @{
 */

#define OPENDAQ_ERRTYPE_SECURITY 0x0Fu

// The authentication method needs credentials, but neither the user nor the credential provider gave any
#define OPENDAQ_ERR_CREDENTIALS_REQUIRED OPENDAQ_ERROR_CODE(OPENDAQ_ERRTYPE_SECURITY, 0x0000u)

// The user cancelled the prompt of the credential provider
#define OPENDAQ_ERR_PROVIDER_CANCELLED OPENDAQ_ERROR_CODE(OPENDAQ_ERRTYPE_SECURITY, 0x0001u)

// The secure connection to the server could not be established, e.g. because the TLS handshake was rejected
#define OPENDAQ_ERR_SECURE_CONNECTION_FAILED OPENDAQ_ERROR_CODE(OPENDAQ_ERRTYPE_SECURITY, 0x0002u)

/*!
 * @}
 */
