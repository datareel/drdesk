// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: cengine.cpp
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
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
void HandleClientRequest(gxSocket client)
// Client thread.
{
  const int rxbuf = 8192;
  char request[rxbuf];
  int rv = client.RecvSome(request, rxbuf - 1);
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

  int i, j, bytes = 0;
  char c[hxBuffSize];
  wxString sbuf;
  wxString hex_out;

  // *(frame->textWin) << rv << "\n";
  PostToWindow(false, wxString(request) + "\n");

  // Read the client data and dump it in HEX
  while(bytes < rv) {
    for(i = 0; (i < hxBuffSize) && (bytes < rv); i++) {
      c[i] = request[bytes++];
    }
      
    for(j = 0; j < i; j++) {
      long xx = (long)c[j];

      // Set fill chars and reset first 24 bits for one byte display
      sbuf.Printf("%.2X", (xx & 0xFF));
      hex_out += sbuf;
      hex_out += " "; // Print one space between the bytes
    }
    
    // Set the line spacing to a minimum of bytes per line
    for(; j < hxBuffSize; j++) hex_out += "   "; // Insert 3 spaces

    // Separate hex output by one tab and denote comments
    // with a semicolon.
    hex_out += "\t"; 
    hex_out += "; ";

    // Filter out any non-printable characters
    for(j = 0; j < i; j++) {
      if(isgraph(c[j])) { // Printable character
	hex_out += c[j];
      }
      else if(c[j] == ' ') { // Space
	hex_out += " ";
      }
      else { // Non-printable character
	hex_out += ".";
      }
    }
    hex_out += "\n";
  }
  PostToWindow(false, hex_out + "\n");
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
    
    // Start a client thread
    try {
      std::thread(HandleClientRequest, std::move(client)).detach();
    }
    catch(const std::system_error &e) {
      PostToWindow(true, wxString(e.what()) + "\n");
    }
  }
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
