# X11-Cursor-Grabber-Cpp
C++ program that works for X11 Window System which prevents the problem of accidental selection in context menu after right mouse button release in Linux OS. It grabs mouse cursor on right mouse button click, what makes this behavior more similar to Windows OS.

There can be a problem in Linux OS, that context menu item can be selected accidentally with right mouse button release on a random context menu item. This can lead to unexpected behaviors, for example, unwanted, accidental shutdown of Linux OS if context menu item contains option "Leave" (in Linux with KDE), or unexpected log out of session.  
In Linux context menu appears immediately after clicking right mouse button is clicked. Furthermore, releasing right mouse button on an item in context menu selects this item.  
For users, who are used to right mouse click behavior, typical for Windows, this can be problematic. Because in Windows context menu appears only after right mouse button is released. Also, context menu item can't be selected with right mouse button click. So it is impossible to cause accidental selection of context menu item this way in Windows.

This program is a solution to this problem. It grabs mouse cursor in place after right mouse button is clicked and shows context menu only after right mouse cursor is released. So this behavior is very similar to Windows. With one exception, that mouse cursor is locked in place, while in Windows it can be freely moved and be used to select items in rectangular region.

This program is based on easystroke project  
https://github.com/thjaeger/easystroke  
Specifically this fork of that project  
https://github.com/higersky/easystroke  

This program encapsulates the minimal part of easystroke project in order to achieve functionality of grabbed mouse cursor after right mouse button click. The most important files of easystroke project in respect of this right mouse cursor behavior fix are these:  
`grabber.cc/grabber.h, handler.cc/handler.h, main.cc/main.h`

This C++ program is directly translated into Python language script that is available in this repository:  
https://github.com/pangratt12345/X11-Cursor-Grabber-Python  

This C++ program uses X library and works in X11 Windows system in Linux. It may not work in Wayland (may work in XWayland partially, but not tested).
To check if you are running X11 or Wayland windowing system in Linux you can run below command:  
`echo $XDG_SESSION_TYPE # prints "x11" or "wayland"`

This program uses X library. Additionally, it uses Xinput2.0 and XTest extensions of X library. So to be able to run this program you need to install these this way:  
`sudo apt install libx11-dev libxi-dev libxtst-dev`  

Easystroke project also can be used to solve this problem of accidental context menu item selections with right mouse button. But easystroke project also has many additional features like drawing on the screen, which are not necessary for this small problem.  
Moreover, easystroke project has some disadvantages for fixing this problem:  
- unnecessary vanishing or change of mouse cursor after right mouse click
- displacement of mouse cursor after right mouse cursor release
- context menu may not show when mouse cursor has been dragged a bit when holding right mouse button
- some applications need free movement of mouse cursor when right mouse button is held, like Blender, Autodesk 3ds Max or applications running in wine. When mouse cursor is grabbed then it is locked in place

This program addresses above problems this way respectively:  
- mouse cursor is not hidden during the grab and is kept as theme default
- mouse cursor is warped back instantly to original location after right mouse release, so no displacement is visually visible on screen
- context menu is always shown even when mouse cursor has been dragged when holding right mouse button
- program has a whitelisted processes list, which disables mouse cursor grabs when whitelisted process is detected and enables cursor grabs when whitelisted process is not detected. Whitelisted processes can be changed anytime in the code

Explanation on how this program works:  
- Program opens X Display, and checks if XTest and XInput2.0 extensions are available.  
- It sets listening SubstructureNotify X events to detect changes in windows hierarchy to determine if whitelisted process window got opened and if mouse cursor grabbing should be enabled or disabled.  
- It starts X event listening loop, in which it enables or disables mouse cursor grabbing feature depending on whether whitelisted process is undetected/detected respectively. This loop blocks main thread on `XNextEvent` call waiting for next X event  
- When mouse cursor grabbing feature is enabled then program additionally listens to mouse press and mouse release XI events using XInput extension. Passive grabbing is set for right mouse button, which locks mouse cursor in place only when `XI_ButtonPress` event is received. Additionally, when this event is received in X event listening loop then original right mouse click location is saved in order to warp to it later on right mouse button release  
Passive grab is set for all pointer devices which can be seen using this command `xinput list`, these devices are named as "X slave pointer"
- Mouse cursor is unlocked during passive grab when right mouse cursor is released. Then `XI_ButtonRelease` event is received in X event listening loop and passive grab is disabled for a short moment to be able to warp mouse cursor back to the original click location and to deliver simulated right mouse click and right mouse release actions to X Server, because these actions are suppressed when passive grab is enabled. These simulated actions are invoked using XTest extension. After warping back and delivering these actions to X server, the passive grab is enabled back.  
