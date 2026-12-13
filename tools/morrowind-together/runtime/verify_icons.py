"""Verify the linked executable icon group against the checked-in ICO."""
import argparse
import ctypes
from ctypes import wintypes
from pathlib import Path
import struct
import sys


def ico_images(path):
    data = path.read_bytes()
    reserved, kind, count = struct.unpack_from("<HHH", data)
    if reserved or kind != 1 or not 1 <= count <= 64:
        raise ValueError(f"Invalid ICO: {path}")
    end = 6 + 16 * count
    images = []
    for i in range(count):
        w, h, colors, zero, planes, depth, length, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
        if zero or not length or offset < end or offset + length > len(data):
            raise ValueError(f"Invalid ICO entry: {path}")
        images.append((w, h, colors, planes, depth, data[offset:offset+length]))
    return images


def executable_images(path):
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    ptr = ctypes.c_void_p
    kernel.LoadLibraryExW.argtypes = [wintypes.LPCWSTR, ptr, wintypes.DWORD]
    kernel.LoadLibraryExW.restype = ptr
    kernel.FreeLibrary.argtypes = [ptr]
    kernel.FindResourceW.argtypes = [ptr, ptr, ptr]
    kernel.FindResourceW.restype = ptr
    kernel.LoadResource.argtypes = [ptr, ptr]
    kernel.LoadResource.restype = ptr
    kernel.SizeofResource.argtypes = [ptr, ptr]
    kernel.SizeofResource.restype = wintypes.DWORD
    kernel.LockResource.argtypes = [ptr]
    kernel.LockResource.restype = ptr
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, ptr, ptr, ptr, ctypes.c_ssize_t)
    kernel.EnumResourceNamesW.argtypes = [ptr, ptr, callback_type, ctypes.c_ssize_t]
    kernel.EnumResourceNamesW.restype = wintypes.BOOL
    handle = kernel.LoadLibraryExW(str(path.resolve()), None, 0x22)
    if not handle:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        groups = []
        @callback_type
        def collect(module, kind, name, unused):
            groups.append(name if name <= 65535 else ctypes.wstring_at(name))
            return True

        def read_resource(kind, name):
            name_buffer = ctypes.create_unicode_buffer(name) if isinstance(name, str) else None
            name_ptr = ctypes.cast(name_buffer, ptr) if name_buffer is not None else ptr(name)
            resource = kernel.FindResourceW(handle, name_ptr, ptr(kind))
            if not resource:
                raise ctypes.WinError(ctypes.get_last_error())
            size = kernel.SizeofResource(handle, resource)
            loaded = kernel.LoadResource(handle, resource)
            address = kernel.LockResource(loaded) if loaded else None
            if not address or not size:
                raise ValueError(f"Empty resource in {path}")
            return ctypes.string_at(address, size)

        if not kernel.EnumResourceNamesW(handle, ptr(14), collect, 0) or not groups:
            raise ValueError(f"No icon group in {path}")
        result = []
        for name in groups:
            group = read_resource(14, name)
            reserved, kind, count = struct.unpack_from("<HHH", group)
            if reserved or kind != 1 or not 1 <= count <= 64 or len(group) < 6 + 14 * count:
                raise ValueError(f"Invalid group in {path}")
            images = []
            for i in range(count):
                w, h, colors, zero, planes, depth, length, ident = struct.unpack_from("<BBBBHHIH", group, 6+14*i)
                image = read_resource(3, ident)
                if zero or len(image) != length:
                    raise ValueError(f"Invalid icon image in {path}")
                images.append((w,h,colors,planes,depth,image))
            result.append(images)
        return result
    finally:
        kernel.FreeLibrary(handle)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", required=True, type=Path)
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("Windows resource inspection requires Windows")
    root = Path(__file__).resolve().parents[3]
    originals = ico_images(root / "files/windows/openmw.ico")
    server = ico_images(root / "files/windows/omwmp-server.ico")
    for filename, expected in (("openmw-mp.exe", originals), ("openmw-launcher.exe", originals), ("openmw-mp-server.exe", server)):
        # Compare dimensions and encoded icon image bytes. Ignore color count,
        # planes and bit depth metadata that resource compilers may normalize.
        def signature(images):
            return sorted((entry[0], entry[1], entry[-1]) for entry in images)
        if not any(signature(images) == signature(expected) for images in executable_images(args.package / filename)):
            raise RuntimeError(f"Unexpected linked icon: {filename}")
        print(f"OMWMP_ICON_OK {filename}", flush=True)


if __name__ == "__main__":
    main()
