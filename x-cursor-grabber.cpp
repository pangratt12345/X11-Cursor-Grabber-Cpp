#include <X11/Xlib.h> // using X11 Windows System library
#include <X11/extensions/XInput2.h> // used for grabbing input devices
#include <X11/extensions/XTest.h> // used for delivering simulated clicks and releases
#include <csignal>
#include <cstdio>
#include <atomic>
#include <fstream>
#include <dirent.h>
#include <set>
#include <map>

Display* x_display; // currently used X display
Window root_window; // top-level window in X windows hierarchy
std::atomic<bool> running(true); // atomic to prevent data races when multiple threads are used
bool pressed = false, grab_enabled = false, verbose_flag = true; // if true verbose_flag then print all logs to stdout
int original_x = 0, original_y = 0; // original location of right mouse button click
int xinput_opcode = 131; // code used by XInput2.0 function calls, usually 131
constexpr int Right_Mouse_Button = Button3; // X Window constant for right mouse button = 3
static const std::set<std::string> Whitelisted_Processes = { // processes for which right mouse button grabbing feature is turned off
        "blender", "autodesk", "wineserver", "wine", "wine64", "wine-preloader", "wine64-preloader",
        "explorer.exe", "services.exe", "winedevice.exe", "plugplay.exe", "rpcss.exe",
};

bool is_process_running(const std::set<std::string>& processes) {
  DIR* dir = opendir("/proc"); // /proc directory contains all processes information in folders for each process
  if (!dir) return false;
  struct dirent* dir_entry;
  while ((dir_entry = readdir(dir)) != nullptr) { // loop over all entries in /proc folder
    if (!isdigit(dir_entry->d_name[0])) continue; // if folder name has letters in it then it is not a process info, then skip it
    std::string pid = dir_entry->d_name; // processes' directories in /proc folder have pids as their names
    std::string cmd_path = "/proc/" + pid + "/comm"; // full path to process comm file, which has only 1 line = process name
    std::ifstream cmd_file(cmd_path);
    if (!cmd_file.is_open()) continue;
    std::string process_name;
    std::getline(cmd_file, process_name);
    if (!process_name.empty() && processes.contains(process_name)) { // std::set::contains method requires at least C++20
      closedir(dir);
      return true;
    }
  }
  closedir(dir);
  return false;
}

void enable_cursor_grabbing(Display* dpy, Window root) {
  int number_of_devices = 0;
  XIDeviceInfo* devices = XIQueryDevice(dpy, XIAllDevices, &number_of_devices);
  if (!devices) throw std::runtime_error("Failed to query XInput2 devices.\n");
  for (int i = 0; i < number_of_devices; ++i) {
    XIDeviceInfo& device = devices[i];
    // only X devices marked as X slave pointer (mouse) (as in xinput list command) are important and being grabbed by this function
    if (device.use != XISlavePointer) continue;
    XIEventMask mask; unsigned char data[3] = {0};
    mask.deviceid = device.deviceid; mask.mask_len = sizeof(data); mask.mask = data;
    XISetMask(mask.mask, XI_ButtonPress); // this line is unnecessary, because XIGrabButton() function causes implicit listening to XI_ButtonPress events (passive grab)
    XISetMask(mask.mask, XI_ButtonRelease); // this line is important to set listening for XI_ButtonRelease events, during passive grab after right mouse button click
    // XIGrabButton doesn't grab mouse cursor instantly, it sets listening to button events and then grabs it in position when XI_ButtonPress event is received (passive grab)
    XIGrabModifiers mods[1] = {{.modifiers = static_cast<int>(XIAnyModifier), .status = 0}};
    XIGrabButton(dpy, device.deviceid, Right_Mouse_Button, root, None,
                 GrabModeAsync, GrabModeAsync, False,
                 &mask, 1, mods);
  }
  XIFreeDeviceInfo(devices);
  grab_enabled = true;
}

void disable_cursor_grabbing(Display* dpy, Window root) {
  int number_of_devices = 0;
  XIDeviceInfo* devices = XIQueryDevice(dpy, XIAllDevices, &number_of_devices);
  if (!devices) throw std::runtime_error("Failed to query XInput2 devices.\n");
  for (int i = 0; i < number_of_devices; ++i) {
    XIDeviceInfo& device = devices[i];
    // only X devices marked as X slave pointer (mouse) (as in xinput list command) are important and being ungrabbed by this function
    if (device.use != XISlavePointer) continue;
    XIGrabModifiers mods[1] = {{.modifiers = static_cast<int>(XIAnyModifier), .status = 0}};
    XIUngrabButton(dpy, device.deviceid, Right_Mouse_Button, root, 1, mods);
  }
  XIFreeDeviceInfo(devices);
  grab_enabled = false;
}

void X_extension_check(Display* dpy) {
  int event_base, error_base, xtest_major, xtest_minor;
  if (XTestQueryExtension(dpy, &event_base, &error_base, &xtest_major, &xtest_minor)) {
    if (verbose_flag) printf("XTest extension is available.\n");
  } else throw std::runtime_error("XTest extension not available\n");
  int event, error;
  if (XQueryExtension(dpy, "XInputExtension", &xinput_opcode, &event, &error)) {
    if (verbose_flag) printf("XInput extension is available.\n");
  } else throw std::runtime_error("XInput extension not available.\n");
  int xi_major = 2, xi_minor = 0;
  if (XIQueryVersion(dpy, &xi_major, &xi_minor) != Success || xi_major < 2)
    throw std::runtime_error("XInput2.0 not available (need at least 2.0).\n");
}

void X_event_loop(Display* dpy, Window root) {
  while (running) {
    if(grab_enabled && is_process_running(Whitelisted_Processes)) {
      if(verbose_flag) printf("Whitelisted process detected, disabling right mouse button grabbing.\n");
      disable_cursor_grabbing(dpy, root);
    } else if(!grab_enabled && !is_process_running(Whitelisted_Processes)) {
      if(verbose_flag) printf("Whitelisted process undetected, enabling right mouse button grabbing.\n");
      enable_cursor_grabbing(dpy, root);
    }

    XEvent x_event;
    XNextEvent(dpy, &x_event); // blocking call that suspends current thread until next X event is received
    if(verbose_flag) printf("XNextEvent, X event code ID: %d\n", x_event.type); // X event code IDs are defined in X.h file
    // generic events are generated only for key presses and key releases from XInput2.0 module, only when passive grab is enabled
    if (x_event.type == GenericEvent && XGetEventData(dpy, &x_event.xcookie)) {
      if (x_event.xcookie.extension == xinput_opcode) {
        int xi_event_type = x_event.xcookie.evtype;
        XIDeviceEvent *xi_event = reinterpret_cast<XIDeviceEvent *>(x_event.xcookie.data); // NOLINT(modernize-use-auto) // auto warning suppression
        if(verbose_flag) printf("XI Extension event code ID: %d\n", x_event.xcookie.evtype); // 4 = XI_ButtonPress, 5 = XI_ButtonRelease
        if (xi_event && xi_event->detail == Right_Mouse_Button) {
          if (xi_event_type == XI_ButtonPress && !pressed) {
            // saving right mouse click location, no need to do anything else here, because mouse cursor will be automatically grabbed by XIGrabButton listener on XI_ButtonPress event (passive grab)
            original_x = (int) xi_event->root_x; original_y = (int) xi_event->root_y;
            if(verbose_flag) printf("[XI2] right mouse button pressed: holding pointer lock at position: (x: %d, y: %d)\n", original_x, original_y);
            pressed = true;
          }
          else if (xi_event_type == XI_ButtonRelease && pressed) {
            if(verbose_flag) printf("[XI2] right mouse button released: showing context menu and releasing pointer lock.\n");
            disable_cursor_grabbing(dpy, root); // release of grab lock and start of the short interval with no grab where simulated mouse click and release is delivered
            // fix for a glitch that sometimes the cursor can be invisibly moved away even when mouse cursor is visually locked in the same position
            XWarpPointer(dpy, None, root, 0, 0, 0, 0, original_x, original_y); // move the pointer back to the original position to assure that it stays in fixed position
            XFlush(dpy); // Ensure the changes are immediately flushed to X display
            XTestFakeButtonEvent(dpy, Right_Mouse_Button, True, CurrentTime); // simulate right mouse button click in the short interval with no passive grab
            XTestFakeButtonEvent(dpy, Right_Mouse_Button, False, CurrentTime); // simulate right mouse button release in the short interval with no passive grab
            XFlush(dpy); // Ensure the changes are immediately flushed to X display
            enable_cursor_grabbing(dpy, root); // end of the short interval with no grab where simulated mouse click and release is delivered
            pressed = false;
          }
        }
      }
      XFreeEventData(dpy, &x_event.xcookie);
    }
  }
}

void handle_signal(int signal_id) {
  std::map<int, std::string> signals = { {SIGINT, "SIGINT"}, {SIGTERM, "SIGTERM"} };
  if(verbose_flag) printf("Received %s signal, exiting gracefully.\n", signals[signal_id].c_str());
  running = false;
  std::exit(0);
}

int main() {
  signal(SIGINT, handle_signal); // handler to exit application gracefully on signal
  signal(SIGTERM, handle_signal); // handler to exit application gracefully on signal

  if (!(x_display = XOpenDisplay(nullptr))) throw std::runtime_error("Failed to open X display.\n");
  X_extension_check(x_display);
  root_window = DefaultRootWindow(x_display);
  // this line is used to trigger X events when windows hierarchy change to determine if right mouse button grabbing is necessary when whitelisted windows are being created or closed
  XSelectInput(x_display, root_window, SubstructureNotifyMask);
  if(verbose_flag) printf("Listening for right mouse button press and release X events, Ctrl+C to exit.\n");
  X_event_loop(x_display, root_window);

  if(grab_enabled) disable_cursor_grabbing(x_display, root_window);
  XCloseDisplay(x_display);
  return 0;
}