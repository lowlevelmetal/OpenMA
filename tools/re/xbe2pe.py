#!/usr/bin/env python3
"""Convert an Xbox executable (XBE) into a flat PE32 image for static analysis.

The PE keeps every section at the virtual address the Xbox loader uses, so
addresses seen in the analysis database are the original game's addresses
(file offset == RVA, image base == XBE base address). The kernel thunk table
becomes the import address table of an `xboxkrnl.exe` import, so calls into
the kernel show up by name.

This is an analysis aid only: the output does not run anywhere. It reads the
retail header fields documented by the Xbox homebrew community (the entry
point and kernel thunk address are stored XOR-encoded with publicly known
retail/debug constants) and never touches the image's signature.

Usage: xbe2pe.py <input.xbe> <output.exe>

Keep both files out of the repository (under local/): they are derived from
the copyrighted retail executable.
"""

import struct
import sys

XOR_EP_RETAIL = 0xA8FC57AB
XOR_EP_DEBUG = 0x94859D4B
XOR_KT_RETAIL = 0x5B6D40B6
XOR_KT_DEBUG = 0xEFB1F152

# xboxkrnl.exe export ordinals (the subset Xbox titles commonly import).
KERNEL_EXPORTS = {
    1: "AvGetSavedDataAddress", 2: "AvSendTVEncoderOption", 3: "AvSetDisplayMode",
    4: "AvSetSavedDataAddress", 5: "DbgBreakPoint", 8: "DbgPrint", 14: "ExAllocatePool",
    15: "ExAllocatePoolWithTag", 16: "ExEventObjectType", 17: "ExFreePool",
    23: "ExQueryPoolBlockSize", 24: "ExQueryNonVolatileSetting", 40: "HalDiskCachePartitionCount",
    41: "HalDiskModelNumber", 42: "HalDiskSerialNumber", 44: "HalGetInterruptVector",
    46: "HalReadWritePCISpace", 47: "HalRegisterShutdownNotification", 49: "HalReturnToFirmware",
    62: "IoBuildSynchronousFsdRequest", 65: "IoCreateDevice", 67: "IoCreateSymbolicLink",
    69: "IoDeleteSymbolicLink", 71: "IoFileObjectType", 74: "IoInvalidDeviceRequest",
    81: "IoStartNextPacket", 83: "IoStartPacket", 84: "IoSynchronousDeviceIoControlRequest",
    85: "IoSynchronousFsdRequest", 86: "IofCallDriver", 87: "IofCompleteRequest", 95: "KeBugCheck",
    97: "KeCancelTimer", 98: "KeConnectInterrupt", 99: "KeDelayExecutionThread",
    100: "KeDisconnectInterrupt", 107: "KeInitializeDpc", 109: "KeInitializeInterrupt",
    113: "KeInitializeTimerEx", 119: "KeInsertQueueDpc", 124: "KeQueryBasePriorityThread",
    126: "KeQueryPerformanceCounter", 127: "KeQueryPerformanceFrequency", 128: "KeQuerySystemTime",
    129: "KeRaiseIrqlToDpcLevel", 137: "KeRemoveQueueDpc", 139: "KeRestoreFloatingPointState",
    142: "KeSaveFloatingPointState", 143: "KeSetBasePriorityThread", 145: "KeSetEvent",
    149: "KeSetTimer", 150: "KeSetTimerEx", 151: "KeStallExecutionProcessor",
    153: "KeSynchronizeExecution", 156: "KeTickCount", 158: "KeWaitForMultipleObjects",
    159: "KeWaitForSingleObject", 160: "KfRaiseIrql", 161: "KfLowerIrql", 164: "LaunchDataPage",
    165: "MmAllocateContiguousMemory", 166: "MmAllocateContiguousMemoryEx",
    168: "MmClaimGpuInstanceMemory", 171: "MmFreeContiguousMemory", 173: "MmGetPhysicalAddress",
    175: "MmLockUnlockBufferPages", 176: "MmLockUnlockPhysicalPage", 178: "MmPersistContiguousMemory",
    179: "MmQueryAddressProtect", 180: "MmQueryAllocationSize", 181: "MmQueryStatistics",
    182: "MmSetAddressProtect", 184: "NtAllocateVirtualMemory", 186: "NtClearEvent", 187: "NtClose",
    189: "NtCreateEvent", 190: "NtCreateFile", 192: "NtCreateMutant", 195: "NtDeleteFile",
    196: "NtDeviceIoControlFile", 198: "NtFlushBuffersFile", 199: "NtFreeVirtualMemory",
    200: "NtFsControlFile", 202: "NtOpenFile", 203: "NtOpenSymbolicLinkObject",
    204: "NtProtectVirtualMemory", 207: "NtQueryDirectoryFile", 211: "NtQueryInformationFile",
    215: "NtQuerySymbolicLinkObject", 217: "NtQueryVirtualMemory", 218: "NtQueryVolumeInformationFile",
    219: "NtReadFile", 221: "NtReleaseMutant", 224: "NtResumeThread", 225: "NtSetEvent",
    226: "NtSetInformationFile", 228: "NtSetSystemTime", 233: "NtWaitForSingleObject",
    234: "NtWaitForSingleObjectEx", 235: "NtWaitForMultipleObjectsEx", 236: "NtWriteFile",
    238: "NtYieldExecution", 246: "ObReferenceObjectByHandle", 247: "ObReferenceObjectByName",
    250: "ObfDereferenceObject", 252: "PhyGetLinkState", 253: "PhyInitialize",
    255: "PsCreateSystemThreadEx", 258: "PsTerminateSystemThread", 259: "PsThreadObjectType",
    260: "RtlAnsiStringToUnicodeString", 269: "RtlCompareMemoryUlong", 277: "RtlEnterCriticalSection",
    279: "RtlEqualString", 289: "RtlInitAnsiString", 291: "RtlInitializeCriticalSection",
    294: "RtlLeaveCriticalSection", 301: "RtlNtStatusToDosError", 302: "RtlRaiseException",
    304: "RtlTimeFieldsToTime", 305: "RtlTimeToTimeFields", 308: "RtlUnicodeStringToAnsiString",
    312: "RtlUnwind", 322: "XboxHardwareInfo", 323: "XboxHDKey", 324: "XboxKrnlVersion",
    325: "XboxSignatureKey", 326: "XeImageFileName", 327: "XeLoadSection", 328: "XeUnloadSection",
    335: "XcSHAInit", 336: "XcSHAUpdate", 337: "XcSHAFinal", 338: "XcRC4Key", 339: "XcRC4Crypt",
    340: "XcHMAC", 344: "XcVerifyPKCS1Signature", 345: "XcModExp", 346: "XcDESKeyParity",
    347: "XcKeyTable", 349: "XcBlockCryptCBC", 353: "XboxLANKey", 354: "XboxAlternateSignatureKeys",
    355: "XePublicKeyData", 356: "HalBootSMCVideoMode", 357: "IdexChannelObject",
    358: "HalIsResetOrShutdownPending", 359: "IoMarkIrpMustComplete", 360: "HalInitiateShutdown",
}

ALIGN = 0x20  # section and file alignment; RVA == file offset


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def align(v, a):
    return (v + a - 1) & ~(a - 1)


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[-4], file=sys.stderr)
        return 2
    xbe = open(sys.argv[1], "rb").read()
    if xbe[:4] != b"XBEH":
        print("not an XBE", file=sys.stderr)
        return 1
    base = u32(xbe, 0x104)
    nsec = u32(xbe, 0x11C)
    shdr = u32(xbe, 0x120) - base
    ep_enc = u32(xbe, 0x128)
    kt_enc = u32(xbe, 0x158)
    timestamp = u32(xbe, 0x114)

    sections = []
    for i in range(nsec):
        o = shdr + i * 0x38
        flags, va, vsize, raw, rsize, name_va = struct.unpack_from("<6I", xbe, o)
        no = name_va - base
        name = xbe[no:xbe.index(b"\0", no)].decode("ascii", "replace")
        sections.append(dict(name=name, flags=flags, va=va, vsize=vsize, raw=raw, rsize=rsize))

    lo = min(s["va"] for s in sections)
    hi = max(s["va"] + s["vsize"] for s in sections)

    def in_image(a):
        return lo <= a < hi

    # The entry point and thunk address are XOR-encoded; pick the key that
    # lands inside the image (retail first).
    ep = next((ep_enc ^ k for k in (XOR_EP_RETAIL, XOR_EP_DEBUG) if in_image(ep_enc ^ k)), None)
    kt = next((kt_enc ^ k for k in (XOR_KT_RETAIL, XOR_KT_DEBUG) if in_image(kt_enc ^ k)), None)
    if ep is None or kt is None:
        print("could not decode entry point / kernel thunk address", file=sys.stderr)
        return 1

    # Flat image: every section at file offset == RVA.
    idata_rva = align(hi - base, ALIGN)
    img = bytearray(idata_rva)
    for s in sections:
        rva = s["va"] - base
        data = xbe[s["raw"]:s["raw"] + s["rsize"]]
        img[rva:rva + len(data)] = data

    # Kernel thunk table -> ordinals.
    kt_rva = kt - base
    ordinals = []
    while True:
        v = u32(img, kt_rva + 4 * len(ordinals))
        if v == 0:
            break
        ordinals.append(v & 0x7FFFFFFF)

    # .idata: descriptor, ILT, hint/name table, dll name.
    idata = bytearray()
    desc_off = 0
    idata += b"\0" * 40  # one descriptor + null terminator
    ilt_off = len(idata)
    idata += b"\0" * (4 * (len(ordinals) + 1))
    names_off = []
    for ordv in ordinals:
        names_off.append(len(idata))
        nm = KERNEL_EXPORTS.get(ordv, "Ordinal_%d" % ordv).encode() + b"\0"
        entry = struct.pack("<H", ordv) + nm
        if len(entry) % 2:
            entry += b"\0"
        idata += entry
    dll_off = len(idata)
    idata += b"xboxkrnl.exe\0"
    idata += b"\0" * (align(len(idata), ALIGN) - len(idata))
    for i, no in enumerate(names_off):
        struct.pack_into("<I", idata, ilt_off + 4 * i, idata_rva + no)
        # The IAT (the original thunk table) gets the same hint/name RVAs.
        struct.pack_into("<I", img, kt_rva + 4 * i, idata_rva + no)
    struct.pack_into("<IIIII", idata, desc_off, idata_rva + ilt_off, 0, 0, idata_rva + dll_off, kt_rva)
    img += idata

    # Headers.
    pe_sections = sections + [dict(name=".idata", flags=0x1, va=base + idata_rva, vsize=len(idata),
                                   raw=None, rsize=len(idata))]
    hdr = bytearray(0x40)
    hdr[0:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, 0x40)
    nt = bytearray()
    nt += b"PE\0\0"
    nt += struct.pack("<HHIIIHH", 0x14C, len(pe_sections), timestamp, 0, 0, 0xE0, 0x010F)
    size_code = sum(s["vsize"] for s in sections if s["flags"] & 4)
    size_data = sum(s["vsize"] for s in sections if not s["flags"] & 4)
    opt = struct.pack(
        "<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII",
        0x10B, 7, 0, size_code, size_data, 0, ep - base, 0x1000, 0, base, ALIGN, ALIGN,
        4, 0, 0, 0, 4, 0, 0, len(img), 0x1000, 0, 2, 0, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    dirs = [(0, 0)] * 16
    dirs[1] = (idata_rva, 40)
    dirs[12] = (kt_rva, 4 * (len(ordinals) + 1))
    opt += b"".join(struct.pack("<II", *d) for d in dirs)
    nt += opt
    for s in pe_sections:
        name = s["name"].encode()[:8].ljust(8, b"\0")
        rva = s["va"] - base
        ch = 0x40000000  # read
        if s["flags"] & 4:
            ch |= 0x20 | 0x20000000  # code, execute
        else:
            ch |= 0x40  # initialized data
        if s["flags"] & 1:
            ch |= 0x80000000  # write
        nt += name + struct.pack("<IIIIIIHHI", s["vsize"], rva, s["rsize"], rva, 0, 0, 0, 0, ch)
    hdr += nt
    if len(hdr) > lo - base:
        print("headers do not fit before the first section", file=sys.stderr)
        return 1
    img[0:len(hdr)] = hdr
    open(sys.argv[2], "wb").write(img)
    print("base %#x entry %#x kernel thunks %#x (%d imports), %d sections -> %s"
          % (base, ep, kt, len(ordinals), len(sections), sys.argv[2]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
