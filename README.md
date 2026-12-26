# Kernel HWID Spoofer

A Windows kernel driver project originally set up to look at hardware identification and anti-cheat behaviour.

This project looks at how software can get hardware IDS via the Windows interfaces and how changing the responses from those interfaces will impact the data that's available to applications.

>Status: Experimental and discontinued. Not been tested since 2025.

## Background

This whole project actually started as a way for me to get my head around reverse engineering and to understand how anti-cheat kernel drivers work.

Creating this driver was a massive learning curve. It taught me a huge amount about Windows internals, kernel memory management, driver dispatch routines, I/O request handling and just how much information Windows gathers about your machine.

It also gave me a much better understanding of how an anti-cheat can use a multitude of hardware identifiers to fingerprint a particular machine, resulting in what is pretty much universally known as a Hardware ID ban.

## Features

The project is experimenting with the following hardware IDS.

### Storage
- HDD and SSD serial numbers
- NVMe serial numbers
- SMART serial numbers
- Partition GUIDs
- Volume GUIDs
- Volume serial numbers

### Networking
- NIC MAC addresses
- Permanent MAC addresses
- Current MAC addresses
- Network neighbor information

### SMBIOS
- System UUID
- System serial number
- Motherboard serial number
- Chassis serial number
- Processor serial number
- RAM serial numbers

### Peripherals
- USB device serial numbers
- HID device information

## Technical Overview

The driver runs in kernel mode and makes use of a number of Windows internals concepts.

- IOCTL hooking
- IRP dispatch handling
- I/O completion routines
- Kernel memory management
- SMBIOS table modification
- Hardware identifier randomization
- Identifier caching and consistency

The general concept of the project is to alter the hardware information that is reported to applications at runtime.

## Challenges

### NSI & ARP Tables

One of the biggest problems we had was reverse engineering the undocumented Windows networking structures, specifically the NSI ARP table.

There was very little information available on these structures. After a few nights of headaches, some WinDbg network debugging and a rather ridiculous number of bug checks I eventually got a handle on their layout.

### PatchGuard

Another big one was dealing with Windows Kernel Patch Protection (commonly known as PatchGuard).

Throughout development we came across a number of issues relating to kernel integrity checks and modifications to driver dispatch routines.

One of the most memorable bug checks was:

- `0x109 — CRITICAL_STRUCTURE_CORRUPTION`

This was probably one of the more interesting bits of the project as it really forced me to get to grips with Windows memory management, page tables and the PE file format.

### Volume GUIDs

Volume GUIDs were a real pain.

Modifying those identifiers on occasion would cause Windows to lose track of certain files and folders, which in turn would lead to all sorts of odd file access problems.

I never did find a completely reliable solution to that problem.

### USB & HID Devices

Something interesting we discovered during development was that a lot of peripherals don't actually expose their unique serial numbers via Windows.

This made USB and HID identification extremely inconsistent from manufacturer to manufacturer and device to device.

## What information was being queried?

During the course of my investigation I saw requests containing the following information.

- NIC MAC addresses
- Disk serial numbers
- Volume GUIDs
- Volume serial numbers
- USB serial numbers
- HID device information
- SMBIOS information
- Partition identifiers

### Evidence (IOCTL Hooks)

```text
1. \??\PhysicalDrive0 : IOCTL_CODE: 0x21009A
2. \??\Nsi : IOCTL_CODE: 0x12001B (IOCTL_NSI_GETALLPARAM)
3. \??\Nsi : IOCTL_CODE: 0x120007 (IOCTL_NSI_GETPARAM)
4. \??\hid#acpi0011#*REDACTED*#{*REDACTED*} : IOCTL_CODE: 0xB01A8 (IOCTL_HID_GET_COLLECTION_INFORMATION)
5. \??\MountPointManager : IOCTL_CODE: 0x6D0030 (IOCTL_MOUNTMGR_QUERY_DOS_VOLUME_PATH)
```



## My Contributions

This project was initially based on SKLib which was a good starting point for getting to grips with hardware ID and Windows kernel development.

Although the fundamental concepts are similar my implementation took a rather different route and used a stand alone kernel driver.

During my testing on Windows 11 24H2 I came across a number of oddities with the original implementation, particularly around network adapters and volume ids.

This got me to go and look at those components in isolation and build my own implementations.

Some of the areas I worked on include:

- Custom IOCTL handling
- Network adapter identification
- Volume and partition identification
- Disk serial number handling
- USB and HID device handling
- SMBIOS modification
- Kernel memory management
- Hardware identifier consistency

Overall it was one of the most educational projects I've worked on and has really improved my understanding of Windows internals.

## Known Issues & Limitations
- The repo as distributed is incomplete.
- Safe driver unloading is not supported.
- Volume GUIDS can cause problems with file access.
- System instability and BSODs are possible.
- The source code has not been retested since 2025.

## Credits

- SKLib (an excellent reference on hardware identification and kernel development) definitely worth a read.
- SkCrypt (a lightweight string encryption library) is used throughout the project.

## Disclaimer

This repo is for educational and research use only.

The source code is provided as-is, without any guarantees of functionality, stability, or compatibility.

This project is no longer actively maintained.
