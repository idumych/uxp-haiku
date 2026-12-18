/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef mozilla_widget_HaikuRemote_h
#define mozilla_widget_HaikuRemote_h

namespace mozilla {
namespace widget {

/*
 * Single launch on Haiku (there is no X11 remoting). Called by XRE early,
 * before the profile is locked.
 *
 * Every instance registers under the executable's own signature (its .rdef
 * sets B_MULTIPLE_LAUNCH), and there is one instance per profile: the
 * default one, or the one -P/-profile names. If a running instance uses
 * this launch's profile, sends it our command line (B_ARGV_RECEIVED,
 * handled by its HaikuApplication through nsICommandLineRunner) and any
 * files the roster queued for us (B_REFS_RECEIVED), and returns true: the
 * caller should then exit quietly. -no-remote/MOZ_NO_REMOTE never hands
 * over; with -profile, later launches for that profile still come to it.
 */
bool HaikuForwardToRunningInstance(int aArgc, char** aArgv);

/*
 * The application's identity, read from the executable's own resources
 * (each browser's .rdef), so the engine names no particular browser:
 *  - HaikuAppSignature(): app_signature, e.g. "application/x-vnd.Basilisk"
 *    (the base one, before any per-profile suffix);
 *  - HaikuAppName(): the "UXP:APP_NAME" string resource, e.g. "Basilisk",
 *    used in notifications and print jobs.
 */
const char* HaikuAppSignature();
const char* HaikuAppName();

}  // namespace widget
}  // namespace mozilla

#endif  // mozilla_widget_HaikuRemote_h
