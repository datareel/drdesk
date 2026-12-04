// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: m_thread.h
// C++ Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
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

Multi-threaded echo server using the DataReel 7 gxSocket class and
C++ standard library threads.
*/
// ----------------------------------------------------------- //   
#ifndef __GX_S_MTHREAD_SERVER_HPP__
#define __GX_S_MTHREAD_SERVER_HPP__

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "gxsocket.h"
#include "drdeskfw/wx_incs.h"
#include "drdeskfw/posttext.h"

// Server configuration
struct  ServerConfig {
  ServerConfig();
  
  // Server configuration variables
  int port;                        // Server's port number
  std::atomic<int> accept_clients; // Ture while accepting 
  std::atomic<int> echo_loop;      // True to keep all connection persistent

  // Window for server messages, or null. Set with the display lock
  // held so a message is never sent to a window being destroyed.
  void SetStatusWindow(wxTextCtrl *win);

  // Synchronization interface
  std::mutex display_lock;         // Mutex used to serialize display writes
  wxTextCtrl *statusWin = nullptr; // wxWidgets text window for server messages
};

// 10/26/2026: DataReel 7 removed gxThread, gxMutex, gxCondition and
// thrPool. The server accepts clients on a std::thread and starts a
// detached std::thread for each client, as the old thread pool did.
class ServerThread
{
public:
  ServerThread() { }
  ~ServerThread();

public: // Server functions
  int InitServer(int max_connections = SOMAXCONN);
  int StartServer(); // Start the thread accepting clients
  void StopServer(); // Stop accepting clients and wait for the thread
  bool IsRunning() const { return server_thread.joinable(); }
  const char *SocketExceptionMessage() const {
    return server.SocketExceptionMessage();
  }

private: 
  void AcceptClients();
  static void HandleClientRequest(gxSocket client);

private: // Server data members
  gxSocket server;
  std::thread server_thread;
};

// --------------------------------------------------------------
// Standalone functions
// --------------------------------------------------------------
void PrintMessage(const char *s1 = " ", const char *s2 = " ", 
		  const char *s3 = " ");
void ReportError(const char *s1 = " ", const char *s2 = " ", 
		 const char *s3 = " ");
int CheckSocketError(const gxSocket *s, const char *mesg = 0, 
		     int report_error = 1);

// Client address without the ::ffff: prefix an IPv4 client has on
// the dual-stack listening socket
std::string ClientAddress(const gxSocket &s);
// --------------------------------------------------------------

// --------------------------------------------------------------
// Globals configuration variables
// --------------------------------------------------------------
extern ServerConfig ServerConfigSruct;
extern ServerConfig *servercfg;
// --------------------------------------------------------------

#endif // __GX_S_MTHREAD_SERVER_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
