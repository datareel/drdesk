// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: m_thread.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team 
// File Creation Date: 09/20/1999
// Date Last Modified: 12/04/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ------------- Program Description and Details ------------- // 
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
#include "m_thread.h"

// --------------------------------------------------------------
// Globals variable initialzation
// --------------------------------------------------------------
// 12/04/2026: at most kMaxClients client threads run at once (more
// are closed at once), and a client that sends nothing for
// kIdleTimeoutSec is disconnected, so idle or many connections cannot
// hold threads and memory without limit.
static const int kMaxClients = 64;
static const int kIdleTimeoutSec = 600;
static std::atomic<int> active_clients{0};

ServerConfig ServerConfigSruct;
ServerConfig *servercfg = &ServerConfigSruct;
// --------------------------------------------------------------

int CheckSocketError(const gxSocket *s, const char *mesg, int report_error)
// Test the socket for an error condition and report the message
// if the "report_error" variable is true. The "mesg" string is used
// display a message with the reported error. Returns true if an
// error was detected for false of no errors where detected. 
{
  if(s->GetSocketError() == gxSOCKET_NO_ERROR) {
    // No socket errors reported
    return 0;
  }
  if(report_error) { // Reporting the error to an output device
    if(mesg) {
      PrintMessage(mesg, "\n", s->SocketExceptionMessage());
    }
    else {
      PrintMessage(s->SocketExceptionMessage());
    }
  }
  return 1;
}

std::string ClientAddress(const gxSocket &s)
{
  std::string ip = s.PeerIPAddress();
  if(ip.compare(0, 7, "::ffff:") == 0) ip.erase(0, 7);
  return ip;
}

void ReportError(const char *s1, const char *s2, const char *s3)
// Thread safe error reporting function.
{
  PrintMessage(s1, s2, s3);
}

void PrintMessage(const char *s1, const char *s2, const char *s3)
// Thread safe write function that will not allow access to
// the critical section until the write operation is complete.
{
  std::lock_guard<std::mutex> lock(servercfg->display_lock);

  // ********** Enter Critical Section ******************* //
  // 10/25/2026: wxWidgets 3 does not allow GUI calls from worker threads
  // (wxMutexGuiEnter() is not supported by wxGTK3), so the message is
  // built here and appended to the text window by the main thread.
  wxString text("\n");
  if(s1) text += s1;
  if(s2) text += s2;
  if(s3) text += s3;
  drdeskfw::PostText(servercfg->statusWin, text);
  // ********** Leave Critical Section ******************* //
}

ServerConfig::ServerConfig()
{
  port = 55507;
  accept_clients = 1;
  echo_loop = 1;
}

void ServerConfig::SetStatusWindow(wxTextCtrl *win)
{
  std::lock_guard<std::mutex> lock(display_lock);
  statusWin = win;
}

ServerThread::~ServerThread()
{
  // A std::thread must not be destroyed while it is running
  StopServer();
}

int ServerThread::InitServer(int max_connections)
// Initialize the server. Returns a non-zero value if any
// errors ocurr.
{
  servercfg->accept_clients = 1;

  // Bind the name to the socket and listen for connections with a
  // specifed backlog
  if(server.Listen(servercfg->port, std::string(), max_connections) != 0) {
    CheckSocketError(&server, "Error initializing server"); 
    server.Close();
    return 1;
  }

  return 0;
}

int ServerThread::StartServer()
// Start the thread accepting clients. Returns a non-zero value if
// the thread could not be started.
{
  try {
    server_thread = std::thread(&ServerThread::AcceptClients, this);
  }
  catch(const std::system_error &) {
    return 1;
  }
  return 0;
}

void ServerThread::StopServer()
// Stop accepting clients and wait for the server thread to exit.
{
  servercfg->accept_clients = 0;
  if(server_thread.joinable()) {
    // Accept() blocks, so connect to the server to wake it up
    gxSocket wakeup;
    wakeup.Connect("localhost", servercfg->port, 5);
    server_thread.join();
  }
  server.Close();
}

void ServerThread::AcceptClients()
{
  while(servercfg->accept_clients) { // Loop accepting client connections

    // Block the server until a client requests service
    gxSocket client = server.Accept();
    if(!servercfg->accept_clients) break;
    if(!client.IsOpen()) continue;

    // NOTE: Getting client info for statistical purposes only
    PrintMessage("Connecting to client: ", ClientAddress(client).c_str());

    // Create thread per client, unless kMaxClients are running
    if(active_clients.fetch_add(1) >= kMaxClients) {
      active_clients--;
      ReportError("Too many clients: connection closed");
      continue; // client closes when it goes out of scope
    }
    try {
      std::thread(&ServerThread::HandleClientRequest, 
		  std::move(client)).detach();
    }
    catch(const std::system_error &) {
      active_clients--;
      ReportError("Error starting client request thread");
    }
  }
}

void ServerThread::HandleClientRequest(gxSocket client)
// Function used to handle a client request.
{
  struct Slot { ~Slot() { active_clients--; } } slot; // kMaxClients count
  const int buf_len = 1500; // Receive buffer size
  char echo_buffer[buf_len];

  int bytes_read = client.RecvSome(echo_buffer, buf_len, kIdleTimeoutSec);
  if(bytes_read < 0) {
    CheckSocketError(&client, "Error reading client socket");
    return;
  }
  
  while(bytes_read > 0) {
    // Echo the message back to the client
    int bytes_moved = client.Send(echo_buffer, bytes_read);
    if(bytes_moved < 0) {
      CheckSocketError(&client, "Error writing to client socket");
      return;
    }
    
    // Keep receiving data from the client
    bytes_read = client.RecvSome(echo_buffer, buf_len, kIdleTimeoutSec);
    if(bytes_read < 0) {
      CheckSocketError(&client, "Error reading client socket");
      return;
    }
  }

  PrintMessage("Client has disconnected");
}
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
