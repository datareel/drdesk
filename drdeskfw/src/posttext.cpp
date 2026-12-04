// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: posttext.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 10/26/2026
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

Thread safe text output for worker threads.

12/04/2026: text posted from worker threads is batched: the first
PostText() to a window queues one call to the main thread, and text
posted before that call runs is added to the same batch, so a busy
server sends one event and one AppendText() per batch instead of one
per message. Windows written this way keep at most kMaxWindowChars
characters; the oldest lines are removed past that, so a server left
running does not grow without limit.
*/
// ----------------------------------------------------------- //
#include "drdeskfw/posttext.h"

#include <mutex>
#include <unordered_map>

namespace drdeskfw {

namespace {

// A text window keeps about this many characters; past it the oldest
// lines are removed down to three quarters of it, so the trim runs
// once per quarter of the limit, not on every append
const size_t kMaxWindowChars = 1000000;

// Text not yet appended, per window. A batch waiting longer than
// kRequeueMs was lost with its window (the call is deleted with it);
// a window created later at the same address starts a new one.
const long kRequeueMs = 2000;

struct PendingText
{
  wxString text;
  wxLongLong queued_ms = 0;
};

std::mutex pending_mtx;
std::unordered_map<wxTextCtrl *, PendingText> pending;

void TrimFront(wxString &s, size_t keep)
// Keeps the last keep characters, from the start of a line
{
  if(s.length() <= keep) return;
  size_t cut = s.length() - keep;
  size_t nl = s.find('\n', cut);
  if(nl != wxString::npos && nl + 1 < s.length()) cut = nl + 1;
  s.erase(0, cut);
}

void AppendLimited(wxTextCtrl *win, wxString text)
{
  TrimFront(text, kMaxWindowChars);
  long have = win->GetLastPosition();
  if(have > 0 && (size_t)have + text.length() > kMaxWindowChars) {
    // Remove whole lines from the top, down to 3/4 of the limit
    long target = (long)(kMaxWindowChars * 3 / 4) - (long)text.length();
    long cut = have - (target > 0 ? target : 0);
    if(cut >= have) win->Clear();
    else {
      long x = 0, y = 0;
      if(win->PositionToXY(cut, &x, &y) && x > 0) {
        long next = win->XYToPosition(0, y + 1);
        if(next > 0 && next < have) cut = next;
      }
      win->Remove(0, cut);
    }
  }
  win->AppendText(text);
}

} // namespace

void PostText(wxTextCtrl *win, const wxString &text)
{
  if(!win || text.empty()) return;
  bool queue = false;
  {
    std::lock_guard<std::mutex> lock(pending_mtx);
    PendingText &p = pending[win];
    wxLongLong now = wxGetUTCTimeMillis();
    queue = p.text.empty() || now - p.queued_ms > kRequeueMs;
    if(p.text.empty()) p.text = text;
    else p.text += text;
    // The main thread is busy (a modal dialog, a slow window): keep
    // only what the window would keep
    if(p.text.length() > kMaxWindowChars + kMaxWindowChars / 4) {
      TrimFront(p.text, kMaxWindowChars);
    }
    if(queue) p.queued_ms = now;
  }
  if(!queue) return;
  win->CallAfter([win]() {
    wxString batch;
    {
      std::lock_guard<std::mutex> lock(pending_mtx);
      auto it = pending.find(win);
      if(it == pending.end()) return;
      batch.swap(it->second.text);
      pending.erase(it);
    }
    if(!batch.empty()) AppendLimited(win, batch);
  });
}

} // namespace drdeskfw
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
