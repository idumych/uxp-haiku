/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef mozilla_widget_HaikuKeyboard_h
#define mozilla_widget_HaikuKeyboard_h

#include <cstdint>
#include "mozilla/EventForwards.h"
#include "mozilla/TextEventDispatcherListener.h"
#include "nsString.h"
#include "HaikuUtils.h"

class nsWindow;

namespace mozilla::widget {

mozilla::Modifiers GetGeckoModifiers(int32_t aHaikuModifiers);

// Native text listener: plain key events and Haiku's input method protocol.
//
// An input method add-on (in the input_server) sends B_INPUT_METHOD_EVENT
// messages to our B_INPUT_METHOD_AWARE view: B_INPUT_METHOD_STARTED (with
// "be:reply_to", where we answer), B_INPUT_METHOD_CHANGED ("be:string",
// "be:clause_start"/"be:clause_end", "be:selection", "be:confirmed"),
// B_INPUT_METHOD_LOCATION_REQUEST (we reply with the screen position of every
// character of the string) and B_INPUT_METHOD_STOPPED. They become Gecko
// composition events here. When Gecko ends a composition itself (a click,
// a focus change), we commit or cancel it at once and send
// B_INPUT_METHOD_STOPPED to the input method.
//
// Everything here runs on the main thread: the BWindow thread only copies
// the message and posts it (nsWindow::OnHaikuInputMethodEvent).
class HaikuTextInputListener final : public TextEventDispatcherListener {
 public:
  NS_DECL_ISUPPORTS

  explicit HaikuTextInputListener(nsWindow* aWindow);
  void Detach();

  NS_IMETHOD NotifyIME(TextEventDispatcher* aTextEventDispatcher,
                       const IMENotification& aNotification) override;
  NS_IMETHOD_(void) OnRemovedFrom(
      TextEventDispatcher* aTextEventDispatcher) override {}
  NS_IMETHOD_(void) WillDispatchKeyboardEvent(
      TextEventDispatcher* aTextEventDispatcher,
      WidgetKeyboardEvent& aKeyboardEvent, uint32_t aIndexOfKeypress,
      void* aData) override {}

  // A B_INPUT_METHOD_EVENT for this window.
  void HandleInputMethodEvent(const BMessage& aMessage);
  // The window lost activation: end any composition.
  void OnWindowDeactivated();

 private:
  ~HaikuTextInputListener() = default;

  already_AddRefed<TextEventDispatcher> GetDispatcher();
  void OnStarted(const BMessage& aMessage);
  void OnChanged(const BMessage& aMessage);
  void OnLocationRequest();
  void ReplyToLocationRequest();
  void OnStopped();
  // Commits the composition as shown (or cancels it) and tells the input
  // method to stop.
  void EndComposition(TextEventDispatcher* aDispatcher, bool aCancel);

  nsWindow* mWindow;  // weak, cleared by Detach()
  // The input method's messenger, from B_INPUT_METHOD_STARTED.
  BMessenger mReplyTo;
  // The current composition string, as the input method sent it.
  nsString mCompositionString;
  // Between B_INPUT_METHOD_STARTED and B_INPUT_METHOD_STOPPED. Like
  // BTextView, other messages are only taken in a transaction: once we have
  // ended one ourselves, what the input method still sends for it (some
  // confirm their text when told to stop) is dropped, and so is text it
  // confirms for another view that just lost the focus.
  bool mInTransaction;
};

class HaikuKeyboard {
 public:
  // Called on the BWindow thread; dispatches to the main thread.
  static void DispatchKeyEvent(nsWindow* aWindow, bool aIsDown, int32_t aKey,
                               int32_t aRawChar, int32_t aModifiers,
                               const char* aBytes, int32_t aNumBytes,
                               bool aIsRepeat);
};

}  // namespace mozilla::widget

#endif  // mozilla_widget_HaikuKeyboard_h
