// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: cengine.cpp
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
  
Application communication engine
*/
// ----------------------------------------------------------- // 
static std::mutex output_lock;   // Serializes output and closing
static bool output_closed = false;

void PostToWindow(bool status_window, const wxString &text)
{
  std::lock_guard<std::mutex> lock(output_lock);
  if(output_closed || !frame) return;
  drdeskfw::PostText(status_window ? frame->statusWin : frame->textWin, text);
}

void CloseWindowOutput()
{
  std::lock_guard<std::mutex> lock(output_lock);
  output_closed = true;
}

std::string ClientAddress(const gxSocket &s)
{
  std::string ip = s.PeerIPAddress();
  if(ip.compare(0, 7, "::ffff:") == 0) ip.erase(0, 7);
  return ip;
}

// 10/25/2026: The server and client threads must not touch GUI controls
// directly (wxGTK3 crashes), so text is handed to the main thread with
// PostToWindow().
//
// 12/04/2026: a client that connects and sends nothing is dropped after
// kRecvTimeoutSec, and at most kMaxClients client threads run at once
// (more are closed at once), so idle or many connections cannot hold
// threads and memory without limit. The hex dump is built with a table
// in one string instead of a Printf() per byte.
static const int kRecvTimeoutSec = 10;
static const int kMaxClients = 64;
static std::atomic<int> active_clients{0};

static void HexDump(const char *data, int len, std::string &out)
{
  static const char hex[] = "0123456789ABCDEF";
  out.reserve(out.size() + (size_t)((len + hxBuffSize - 1) / hxBuffSize) *
	      (hxBuffSize * 4 + 4));
  for(int line = 0; line < len; line += hxBuffSize) {
    int n = len - line < hxBuffSize ? len - line : hxBuffSize;
    for(int j = 0; j < n; j++) {
      unsigned char b = (unsigned char)data[line + j];
      out += hex[b >> 4];
      out += hex[b & 0x0F];
      out += ' '; // One space between the bytes
    }
    // Keep the text column lined up on a short last line
    out.append((size_t)(hxBuffSize - n) * 3, ' ');
    // Separate hex output by one tab and denote comments with a semicolon
    out += "\t; ";
    // Filter out any non-printable characters
    for(int j = 0; j < n; j++) {
      unsigned char b = (unsigned char)data[line + j];
      out += (b == ' ' || isgraph(b)) ? (char)b : '.';
    }
    out += '\n';
  }
}

void HandleClientRequest(gxSocket client)
// Client thread.
{
  struct Slot { ~Slot() { active_clients--; } } slot;

  const int rxbuf = 8192;
  char request[rxbuf];
  int rv = client.RecvSome(request, rxbuf - 1, kRecvTimeoutSec);
  if(rv < 0) rv = 0;
  request[rv] = 0; // Null terminate the buffer
  
  // Send a message back to the client and close the connection.
  const char *test_page = "HTTP/1.0 200 OK\r\nServer: gxThread\r\nConnection: \
 close\r\n\r\n<HTML>\n<HEAD>\n<TITLE> gxThread Test Page </TITLE>\n</HEAD>\
 <BODY><CENTER><H1>gxThread Test Page</H1></CENTER><HR><PRE>Response from the \
 multi-threaded HTTP server</PRE><HR><CENTER>End of document</CENTER>\n</BODY>\
 \n</HTML>";
  
  client.Send(test_page, (int)strlen(test_page));
  client.Close();

  // The request as text, then the bytes in hex. Control characters
  // (a NUL included) show as dots, and a request that is not UTF-8 is
  // read as Latin-1, so the text window always gets valid text.
  std::string shown(request, (size_t)rv);
  for(char &ch : shown) {
    unsigned char b = (unsigned char)ch;
    if((b < 0x20 && b != '\r' && b != '\n' && b != '\t') || b == 0x7f) ch = '.';
  }
  wxString text = wxString::FromUTF8(shown.data(), shown.size());
  if(text.empty() && !shown.empty()) text = wxString(shown.data(), wxConvISO8859_1, shown.size());
  std::string hex_out;
  HexDump(request, rv, hex_out);
  hex_out += '\n';
  PostToWindow(false, text + "\n" + wxString(hex_out.c_str(), wxConvISO8859_1));
}

void MainFrame::ServerThread()
{
  unsigned short port = progcfg->port_number;
  gxSocket server;

  PostToWindow(true, "Initializing the TCP server...\n");

  int rv = server.Listen(port);
  if(rv != 0) {
    PostToWindow(true, wxString(server.SocketExceptionMessage()) + "\n");
    return;
  }
  
  // Get the host name assigned to this machine
  std::string hostname = gxSocket::HostName();
  
  PostToWindow(true, wxString::Format("Opening TCP server on host %s\n",
					hostname.c_str()));
  PostToWindow(true, wxString::Format("Listening on port %d\n", (int)port));
  
  while(server_running) { // Loop accepting connections until stopped

    // Block the server until a client requests service
    gxSocket client = server.Accept();
    if(!server_running) break; // Woken up by StopServer()
    if(!client.IsOpen()) {
      PostToWindow(true, wxString(server.SocketExceptionMessage()) + "\n");
      continue;
    }
    
    // Get the client info
    PostToWindow(true,
	     wxString::Format("Recieved request from %s remote port %d\n",
			      ClientAddress(client).c_str(), client.PeerPort()));
    
    // Start a client thread, unless kMaxClients are running
    if(active_clients.fetch_add(1) >= kMaxClients) {
      active_clients--;
      PostToWindow(true, wxString::Format("Too many clients (%d): closed\n", kMaxClients));
      continue; // client closes when it goes out of scope
    }
    try {
      std::thread(HandleClientRequest, std::move(client)).detach();
    }
    catch(const std::system_error &e) {
      active_clients--;
      PostToWindow(true, wxString(e.what()) + "\n");
    }
  }
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
