// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: cengine.cpp
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ---------- Include File Description and Details  ---------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or
modify it under the terms of the GNU Lesser General Public
License as published by the Free Software Foundation; either
version 3 of the License, or (at your option) any later version.
 
This library is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public
License along with this library. If not, see
<https://www.gnu.org/licenses/>.

Application communication engine
*/
// ----------------------------------------------------------- // 
#ifndef __COMMUNICATION_ENGINE_HPP__
#define __COMMUNICATION_ENGINE_HPP__

// 10/26/2026: DataReel 7 removed gxThread and the single socket server
// model (RemoteRecv/RemoteSend). Accept() returns each client as its own
// gxSocket, which a detached std::thread handles.

// Read the client request, send the test page, and show the request
// and its hex dump in the main frame's text window.
void HandleClientRequest(gxSocket client);

// Client address without the ::ffff: prefix an IPv4 client has on
// the dual-stack listening socket
std::string ClientAddress(const gxSocket &s);

// Text output from the server and client threads to the main frame's
// status window (status_window true) or text window. Nothing is
// written after CloseWindowOutput(), which the frame calls when it
// closes so no thread writes to a destroyed window.
void PostToWindow(bool status_window, const wxString &text);
void CloseWindowOutput();

#endif // __COMMUNICATION_ENGINE_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
