#pragma once

#include "geometry.h"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

#include <string>

#ifdef __OBJC__
@class NSString;
#endif

namespace cp {

double PrimaryScreenHeight();
CGRect ToCocoaRect(const RectI& rect);
RectI FromCocoaRect(CGRect rect);

#ifdef __OBJC__
NSString* ToNSString(const std::wstring& text);
std::wstring FromNSString(NSString* text);
#endif

}
