// Suite 5153 - Cocoa view host
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace s5153 {

class Shared;
struct PanelState;
class Panel;

// Hosts the cairo Panel inside an NSView.  The panel draws straight from
// Shared/PanelState, so the view just ticks the panel, lets the plug-in ask
// the host for a process call when a control changed, and repaints.
class CocoaView {
public:
  CocoaView();
  ~CocoaView();
  CocoaView(const CocoaView&) = delete;
  CocoaView& operator=(const CocoaView&) = delete;

  void setContent(Panel* panel, Shared* shared, PanelState* state);
  void attach(void* parentNsView);
  void detach();
  void resize(int width, int height);

  // Called with the paths of files dropped onto the editor (IR import).
  std::function<void(const std::vector<std::string>&)> onFilesDropped;

  // Called from the refresh timer when the panel changed a parameter, so the
  // plug-in can ask the host for a process call and report the new values.
  std::function<void()> requestFlush;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace s5153
