# Third-party notices

The 0BSD license applies to the original work in Sower Linux. The project contains adapted declarations from the [REAPER SDK](https://github.com/justinfrankel/reaper-sdk) and uses the [WDL SWELL](https://github.com/justinfrankel/WDL) window API supplied by REAPER. These declarations have been reduced and adapted for Linux. Their original notices are retained below and in [reaper_api.h](src/reaper_api.h).

## Cockos REAPER SDK and SWELL

    Copyright (C) 2006-2015, Cockos Incorporated
    Copyright 2006 and later, Cockos Incorporated
    Copyright (C) 2006 and later, Cockos, Inc.

    This software is provided 'as-is', without any express or implied
    warranty.  In no event will the authors be held liable for any damages
    arising from the use of this software.

    Permission is granted to anyone to use this software for any purpose,
    including commercial applications, and to alter it and redistribute it
    freely, subject to the following restrictions:

    1. The origin of this software must not be misrepresented; you must not
       claim that you wrote the original software. If you use this software
       in a product, an acknowledgment in the product documentation would be
       appreciated but is not required.
    2. Altered source versions must be plainly marked as such, and must not be
       misrepresented as being the original software.
    3. This notice may not be removed or altered from any source distribution.


## Runtime dependencies

The extension dynamically links to GTK 3, GDK, GLib, Cairo and Pango supplied by the Linux distribution. REAPER and these libraries are installed separately. No Windows binaries, original Sower assets or third-party instruments are included.
