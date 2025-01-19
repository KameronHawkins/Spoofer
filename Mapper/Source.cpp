#include "Spoof.h"
//#include <fltKernel.h>
#include "ksocket.h"
#include "berkeley.h"
#include <ntstrsafe.h>
#include "md5.h"

PDEVICE_OBJECT g_DeviceObject;
UNICODE_STRING g_DosName;
UNICODE_STRING g_DeviceName;

VOID CleanupDriver(PDRIVER_OBJECT pDriverObject) {
    UNREFERENCED_PARAMETER(pDriverObject);


    if (g_DeviceObject) {
        IoDeleteSymbolicLink(&g_DosName);
        IoDeleteDevice(g_DeviceObject);
        g_DeviceObject = nullptr;
    }

    if (OriginalHandlers::gFltMgrObject) {
        OriginalHandlers::gFltMgrObject->MajorFunction[IRP_MJ_QUERY_VOLUME_INFORMATION] = OriginalHandlers::gOriginalFltMgrDeviceControl;
        ObDereferenceObject(OriginalHandlers::gFltMgrObject);
        OriginalHandlers::gFltMgrObject = nullptr;

        if(OriginalHandlers::gFltMgrHookBuffer)
            ExFreePool(OriginalHandlers::gFltMgrHookBuffer);
    }

    if (OriginalHandlers::gHidDriverObject) {
        OriginalHandlers::gHidDriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalHidDeviceControl;

        if (HIDMemory::gHidHookBuffer)
            ExFreePool(HIDMemory::gHidHookBuffer);

    }

    if (OriginalHandlers::gTcpDriverObject) {
        OriginalHandlers::gTcpDriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalTcpDeviceControl;
        OriginalHandlers::gTcpDriverObject = nullptr;

        if (NICMemory::gTcpHookBuffer)
            ExFreePool(NICMemory::gTcpHookBuffer);
    }

    if (OriginalHandlers::gNsiProxyDriverObject) {
        OriginalHandlers::gNsiProxyDriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalNsiProxyDeviceControl;
        ObDereferenceObject(OriginalHandlers::gNsiProxyDriverObject);
        OriginalHandlers::gNsiProxyDriverObject = nullptr;

        if (NICMemory::gNsiHookBuffer)
            ExFreePool(NICMemory::gNsiHookBuffer);

    }

    if (NICs.Length > 0) {
        for (DWORD i = 0; i < NICs.Length; ++i) {
            PDRIVER_OBJECT driver = NICs.Drivers[i].DriverObject;

            if (driver) {
                driver->MajorFunction[IRP_MJ_DEVICE_CONTROL] = NICs.Drivers[i].Original;

            }

            if (NICs.Drivers[i].HookBuffer) {
                ExFreePool(NICs.Drivers[i].HookBuffer);
            }

        }
        NICs.Length = 0;
    }

    if (OriginalHandlers::gMountMgrDriverObject) {
        OriginalHandlers::gMountMgrDriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalMountMgrDeviceControl;
        ObDereferenceObject(OriginalHandlers::gMountMgrDriverObject);
        OriginalHandlers::gMountMgrDriverObject = nullptr;

        if (OriginalHandlers::gMountMgrHookBuffer)
            ExFreePool(OriginalHandlers::gMountMgrHookBuffer);

    }

    if (OriginalHandlers::gPartMgrDriverObject) {
        OriginalHandlers::gPartMgrDriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalPartMgrDeviceControl;
        ObDereferenceObject(OriginalHandlers::gPartMgrDriverObject);
        OriginalHandlers::gPartMgrDriverObject = nullptr;

        if (DiskMemory::gPartMgrHookBuffer)
            ExFreePool(DiskMemory::gPartMgrHookBuffer);

    }

    if (OriginalHandlers::gNvmeDriverObject) {
        OriginalHandlers::gNvmeDriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalNvmeDeviceControl;
        ObDereferenceObject(OriginalHandlers::gNvmeDriverObject);
        OriginalHandlers::gNvmeDriverObject = nullptr;

        if (DiskMemory::gStorNvmeHookBuffer)
            ExFreePool(DiskMemory::gStorNvmeHookBuffer);

    }

    if (OriginalHandlers::gStorahciObject) {
        OriginalHandlers::gStorahciObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = OriginalHandlers::gOriginalStorahciDeviceControl;
        ObDereferenceObject(OriginalHandlers::gStorahciObject);
        OriginalHandlers::gStorahciObject = nullptr;

        if (DiskMemory::gStorahciHookBuffer)
            ExFreePool(DiskMemory::gStorahciHookBuffer);

    }

    if (g_DiskHooks.HookInfo[0].DeviceObject) {
        for (ULONG i = 0; i < g_DiskHooks.Length; ++i) {
            PDEVICE_OBJECT Device = g_DiskHooks.HookInfo[i].DeviceObject;

            Device->DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = g_DiskHooks.HookInfo[i].OriginalHandler;

            if (g_DiskHooks.HookInfo[i].HookBuffer) {
                ExFreePool(g_DiskHooks.HookInfo[i].HookBuffer);
            }



        }
    }

    if (Devices && DiskMemory::DiskMDL) {
        MmUnmapLockedPages(Devices, DiskMemory::DiskMDL);
        MmFreePagesFromMdl(DiskMemory::DiskMDL);
        ExFreePool(DiskMemory::DiskMDL);
    }
    
    if (g_USBHooks.Drivers->DriverObject) {
        for (DWORD i = 0; i < g_USBHooks.Length; i++) {
            auto usb = &g_USBHooks.Drivers[i];
            if (usb->DriverObject) {
                usb->DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = usb->Original;
                ObDereferenceObject(usb->DriverObject);
                usb->DriverObject = nullptr;
                usb->Original = nullptr;
            }

            if (g_USBHooks.Drivers[i].HookBuffer)
                ExFreePool(g_USBHooks.Drivers[i].HookBuffer);

        }
        g_USBHooks.Length = 0;
        RtlZeroMemory(&g_USBHooks, sizeof(g_USBHooks));
    }


}


NTSTATUS MyDriverCreateClose(PDEVICE_OBJECT pDeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(pDeviceObject);

    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;

    IoCompleteRequest(Irp, IO_NO_INCREMENT);

    return STATUS_SUCCESS;
}

// Endpoint and timer interval
#define END_POINT_REAUTH "/api/external/auth/refresh"
#define END_POINT_INTEGRITY "/api/external/driver/integrity"


UNICODE_STRING gDriverFilePath{};
UNICODE_STRING gRefreshToken{};
CHAR gAnsiRefreshToken[1000] = { 0 };
HANDLE gRefreshThread{};
PDRIVER_OBJECT gDriverObject{};

#define INVALID_SOCKET -1

NTSTATUS Sleep(ULONGLONG milliseconds)
{
    LARGE_INTEGER delay;
    ULONG* split;

    milliseconds *= 1000000;

    milliseconds /= 100;

    milliseconds = -milliseconds;

    split = (ULONG*)&milliseconds;

    delay.LowPart = *split;

    split++;

    delay.HighPart = *split;


    KeDelayExecutionThread(KernelMode, 0, &delay);

    return STATUS_SUCCESS;
}

NTSTATUS ReadRegistrySubKeyRT(PUNICODE_STRING RegistryPath, PUNICODE_STRING ValueName, PUNICODE_STRING OutValue) {
    NTSTATUS status;
    HANDLE hKey = NULL;
    OBJECT_ATTRIBUTES objAttr;
    ULONG valueLength = 0;
    PKEY_VALUE_PARTIAL_INFORMATION pValueInfo = NULL;

    // Initialize the object attributes for the registry path
    InitializeObjectAttributes(&objAttr, RegistryPath, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE, NULL, NULL);

    // Open the registry key
    status = ZwOpenKey(&hKey, KEY_READ, &objAttr);
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to open registry key. Status: 0x%08X\n", status);
        return status;
    }

    // Query the size of the value
    status = ZwQueryValueKey(hKey, ValueName, KeyValuePartialInformation, NULL, 0, &valueLength);
    if (status != STATUS_BUFFER_TOO_SMALL && status != STATUS_BUFFER_OVERFLOW) {
        DbgPrintEx(0, 0, "Failed to query registry value size. Status: 0x%08X\n", status);
        ZwClose(hKey);
        return status;
    }

    // Allocate memory for the value information
    pValueInfo = (PKEY_VALUE_PARTIAL_INFORMATION)ExAllocatePoolWithTag(PagedPool, valueLength, 'RegT');
    if (!pValueInfo) {
        DbgPrintEx(0, 0, "Failed to allocate memory for registry value.\n");
        ZwClose(hKey);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Query the value
    status = ZwQueryValueKey(hKey, ValueName, KeyValuePartialInformation, pValueInfo, valueLength, &valueLength);
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to query registry value. Status: 0x%08X\n", status);
        ExFreePoolWithTag(pValueInfo, 'RegT');
        ZwClose(hKey);
        return status;
    }

    // Check if the value type is REG_SZ
    /*if (pValueInfo->Type != REG_SZ) {
        DbgPrintEx(0, 0, "Registry value is not of type REG_SZ. Type: %u\n", pValueInfo->Type);
        ExFreePoolWithTag(pValueInfo, 'RegT');
        ZwClose(hKey);
        return STATUS_OBJECT_TYPE_MISMATCH;
    }*/

    // Copy the value data to the output UNICODE_STRING
    USHORT stringSize = (USHORT)pValueInfo->DataLength;
    OutValue->Buffer = (PWCHAR)ExAllocatePoolWithTag(PagedPool, stringSize, 'ValT');
    if (!OutValue->Buffer) {
        DbgPrintEx(0, 0, "Failed to allocate memory for output value.\n");
        ExFreePoolWithTag(pValueInfo, 'RegT');
        ZwClose(hKey);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    RtlCopyMemory(OutValue->Buffer, pValueInfo->Data, stringSize);
    OutValue->Length = stringSize - sizeof(WCHAR); // Exclude null terminator
    OutValue->MaximumLength = stringSize;

    // Clean up
    ExFreePoolWithTag(pValueInfo, 'RegT');
    ZwClose(hKey);

    DbgPrintEx(0, 0, "Successfully read registry value: %wZ\n", OutValue);
    return STATUS_SUCCESS;
}

BOOLEAN ExtractRefreshToken(const char* jsonResponse, size_t jsonResponseLength, char* refreshTokenBuffer, size_t refreshTokenBufferLength) {
    const char* refreshTokenKey = "\"refreshToken\"";
    char* refreshTokenStart = NULL;
    char* refreshTokenEnd = NULL;

    // Ensure buffer is empty
    RtlZeroMemory(refreshTokenBuffer, refreshTokenBufferLength);

    // Locate the key
    refreshTokenStart = strstr(jsonResponse, refreshTokenKey);
    if (!refreshTokenStart) {
        DbgPrintEx(0, 0, "RefreshToken key not found in JSON response\n");
        return FALSE;
    }

    // Move to the value after the key
    refreshTokenStart = strchr(refreshTokenStart, ':');
    if (!refreshTokenStart) {
        DbgPrintEx(0, 0, "Malformed JSON: Missing colon after RefreshToken key\n");
        return FALSE;
    }

    refreshTokenStart++;
    while (*refreshTokenStart == ' ' || *refreshTokenStart == '\"') {
        refreshTokenStart++;
    }

    refreshTokenEnd = refreshTokenStart;
    while (*refreshTokenEnd && *refreshTokenEnd != '\"') {
        refreshTokenEnd++;
    }

    if (*refreshTokenEnd != '\"') {
        DbgPrintEx(0, 0, "Malformed JSON: Missing closing quote for RefreshToken value\n");
        return FALSE;
    }

    size_t tokenLength = refreshTokenEnd - refreshTokenStart;
    if (tokenLength >= refreshTokenBufferLength) {
        DbgPrintEx(0, 0, "RefreshToken buffer is too small to hold the token value\n");
        return FALSE;
    }

    RtlStringCchCopyNA(refreshTokenBuffer, refreshTokenBufferLength, refreshTokenStart, tokenLength);

    return TRUE;
}

NTSTATUS ConvertUnicodeToAnsi(const UNICODE_STRING& unicodeString, char* ansiBuffer, size_t bufferSize) {
    return RtlUnicodeToMultiByteN(ansiBuffer, bufferSize, NULL, unicodeString.Buffer, unicodeString.Length);
}

NTSTATUS FormatJsonPayload(const char* refreshToken, char* jsonPayload, size_t payloadSize) {
    return RtlStringCchPrintfA(jsonPayload, payloadSize, "{\"refreshToken\":\"%s\"}", refreshToken);
}

NTSTATUS CreateHttpRequest(const char* jsonPayload, char* sendBuffer, size_t bufferSize, const char* endPoint) {
    int contentLength = strlen(jsonPayload);
    return RtlStringCchPrintfA(
        sendBuffer,
        bufferSize,
        "POST %s HTTP/1.1\r\n"
        "Host: arsenic.cc\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        endPoint,
        contentLength,
        jsonPayload
    );
}

NTSTATUS EstablishConnection(const char* host, const char* port, int& socketConnection, struct addrinfo*& res) {
    struct addrinfo hints = { 0 };
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int result = getaddrinfo(host, port, &hints, &res);
    if (result != 0) {
        DbgPrintEx(0, 0, "getaddrinfo failed: %d\n", result);
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    socketConnection = socket_connection(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socketConnection == INVALID_SOCKET) {
        DbgPrintEx(0, 0, "Failed to create socket\n");
        freeaddrinfo(res);
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    result = connect(socketConnection, res->ai_addr, (int)res->ai_addrlen);
    if (result != 0) {
        DbgPrintEx(0, 0, "Failed to connect to server\n");
        closesocket(socketConnection);
        freeaddrinfo(res);
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    return STATUS_SUCCESS;
}

NTSTATUS SendHttpRequest(int socketConnection, const char* sendBuffer, char* responseBuffer, size_t responseBufferSize) {
    int result = send(socketConnection, sendBuffer, strlen(sendBuffer), 0);
    if (result <= 0) {
        DbgPrintEx(0, 0, "Failed to send HTTP request\n");
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    result = recv(socketConnection, responseBuffer, responseBufferSize, 0);
    if (result <= 0) {
        DbgPrintEx(0, 0, "Failed to receive HTTP response\n");
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    responseBuffer[responseBufferSize - 1] = '\0'; // Ensure null-termination
    return STATUS_SUCCESS;
}

NTSTATUS RefreshTokenThread() {
    char responseBuffer[4096] = { 0 };
    char jsonPayload[2048] = { 0 };
    char sendBuffer[4096] = { 0 };
    char newRefreshToken[1024] = { 0 };

    NTSTATUS status = KsInitialize();
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to initialize socket!\n");
        return STATUS_UNSUCCESSFUL;
    }

    int socketConnection = -1;
    struct addrinfo* res = nullptr;
    int failedAttempts = 0;
    const int maxFailedAttempts = 5; // Threshold for unloading the driver.

    while (TRUE) {
        status = FormatJsonPayload(gAnsiRefreshToken, jsonPayload, sizeof(jsonPayload));
        if (!NT_SUCCESS(status)) {
            DbgPrintEx(0, 0, "Failed to format JSON payload!\n");
            break; // Exit the loop in case of critical errors.
        }

        status = CreateHttpRequest(jsonPayload, sendBuffer, sizeof(sendBuffer), END_POINT_REAUTH);
        if (!NT_SUCCESS(status)) {
            DbgPrintEx(0, 0, "Failed to create HTTP request!\n");
            break; // Exit the loop in case of critical errors.
        }

        status = EstablishConnection("arsenic.cc", "80", socketConnection, res);
        if (!NT_SUCCESS(status)) {
            failedAttempts++;
            DbgPrintEx(0, 0, "Failed to establish connection! Attempt %d/%d\n", failedAttempts, maxFailedAttempts);

            if (failedAttempts >= maxFailedAttempts) {
                DbgPrintEx(0, 0, "Max failed attempts reached. Unloading driver.\n");
                socketConnection = -1;
                res = nullptr;
                break; // Exit the loop after reaching max failed attempts.
            }

            Sleep(60000); // Wait before retrying.
            continue;
        }

        // Reset the failure counter on successful connection.
        failedAttempts = 0;

        status = SendHttpRequest(socketConnection, sendBuffer, responseBuffer, sizeof(responseBuffer));
        if (NT_SUCCESS(status)) {
            if (!ExtractRefreshToken(responseBuffer, sizeof(responseBuffer), newRefreshToken, sizeof(newRefreshToken))) {
                DbgPrintEx(0, 0, "Failed to extract refresh token from JSON response\n");
            }
            else {
                DbgPrintEx(0, 0, "Extracted RefreshToken: %s\n", newRefreshToken);
            }
        }
        else {
            DbgPrintEx(0, 0, "Failed to send HTTP request\n");
        }

        if (socketConnection >= 1) {
            closesocket(socketConnection);
            if (res != nullptr)
                freeaddrinfo(res);
        }

        Sleep(240000); // Wait 4 minutes before the next heartbeat.
    }

    if (socketConnection >= 1) {
        closesocket(socketConnection);
        if (res != nullptr)
            freeaddrinfo(res);
    }
    KsDestroy();

    DbgPrintEx(0, 0, "Calling DriverUnload to unload the driver.\n");
    CleanupDriver(gDriverObject); // Call the unload routine.
    return STATUS_SUCCESS; // This return is just a formality; PsTerminateSystemThread stops execution.
}

NTSTATUS GetDriverIntegrity(char* driverHash, size_t hashSize) {
    char responseBuffer[4096] = { 0 };
    char jsonPayload[2048] = { 0 };
    char sendBuffer[4096] = { 0 };

    NTSTATUS status = KsInitialize();

    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "failed to initialize socket!\n\n");
        return STATUS_UNSUCCESSFUL;
    }

    // Format JSON payload
    status = FormatJsonPayload(gAnsiRefreshToken, jsonPayload, sizeof(jsonPayload));
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to format json payload!\n");
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    // Create HTTP request buffer
    status = CreateHttpRequest(jsonPayload, sendBuffer, sizeof(sendBuffer), END_POINT_INTEGRITY);
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to create HTTP request!\n");
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    // Establish connection
    int socketConnection = -1;
    struct addrinfo* res = nullptr;
    status = EstablishConnection("arsenic.cc", "80", socketConnection, res);
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to establish connection!\n");
        return STATUS_INVALID_NETWORK_RESPONSE;
    }

    // Send HTTP request and receive response
    status = SendHttpRequest(socketConnection, sendBuffer, responseBuffer, sizeof(responseBuffer));
    if (NT_SUCCESS(status)) {
        char* currentLine = responseBuffer;
        char* hashStart = NULL;

        while (currentLine != NULL) {
            currentLine = strchr(currentLine, '\n');
            if (currentLine) {
                currentLine++;
            }

            if (currentLine && strspn(currentLine, "0123456789abcdefABCDEF") == 32) {
                hashStart = currentLine;
                break;
            }
        }

        if (hashStart != NULL) {
            size_t hashLength = 32;
            if (hashLength < hashSize) {
                memcpy(driverHash, hashStart, hashLength);
                driverHash[hashLength] = '\0';
                DbgPrintEx(0, 0, "Driver Hash: %s\n", driverHash);
            }
            else {
                DbgPrintEx(0, 0, "Buffer too small for the hash!\n");
                status = STATUS_BUFFER_TOO_SMALL;
            }
        }
        else {
            DbgPrintEx(0, 0, "Failed to extract driver hash from response!\n");
            status = STATUS_INVALID_NETWORK_RESPONSE;
        }
    }
    else {
        DbgPrintEx(0, 0, "Failed to send HTTP request or receive response!\n");
    }

    closesocket(socketConnection);
    freeaddrinfo(res);

    DbgPrintEx(0, 0, "Done! Driver hash retrieved.\n\n");
    KsDestroy();
    return status;
}

NTSTATUS PrependSystemRootToPath(PUNICODE_STRING OriginalPath, PUNICODE_STRING FullPath) {
    UNICODE_STRING systemRootPrefix = RTL_CONSTANT_STRING(L"\\SystemRoot\\");
    USHORT totalLength = systemRootPrefix.Length + OriginalPath->Length;

    // Allocate memory for the combined path
    PWSTR newBuffer = (PWSTR)ExAllocatePoolWithTag(NonPagedPool, totalLength + sizeof(UNICODE_NULL), 'Path');
    if (!newBuffer) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    // Initialize the new UNICODE_STRING
    RtlZeroMemory(newBuffer, totalLength + sizeof(UNICODE_NULL));
    FullPath->Buffer = newBuffer;
    FullPath->MaximumLength = totalLength + sizeof(UNICODE_NULL);
    FullPath->Length = 0;

    // Append \SystemRoot\ and the original path
    NTSTATUS status = RtlAppendUnicodeStringToString(FullPath, &systemRootPrefix);
    if (NT_SUCCESS(status)) {
        status = RtlAppendUnicodeStringToString(FullPath, OriginalPath);
    }

    if (!NT_SUCCESS(status)) {
        ExFreePoolWithTag(newBuffer, 'Path');
        RtlZeroMemory(FullPath, sizeof(UNICODE_STRING));
    }

    return status;
}

NTSTATUS ComputeFileMD5Hash(PCUNICODE_STRING FilePath, CHAR* MD5HashBuffer, ULONG MD5HashBufferSize) {
    HANDLE fileHandle = NULL;
    OBJECT_ATTRIBUTES objectAttributes;
    IO_STATUS_BLOCK ioStatusBlock;
    NTSTATUS status;
    UCHAR readBuffer[4096] = { 0 };
    md5_state_t state;
    md5_byte_t hash[16];

    if (MD5HashBufferSize < 33) {
        return STATUS_BUFFER_TOO_SMALL;
    }

    // Initialize object attributes
    InitializeObjectAttributes(&objectAttributes, (PUNICODE_STRING)FilePath, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, NULL, NULL);

    // Open the file
    status = ZwCreateFile(
        &fileHandle,
        GENERIC_READ,
        &objectAttributes,
        &ioStatusBlock,
        NULL,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ,
        FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT,
        NULL,
        0
    );

    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to open file: %wZ. Status: 0x%08X\n", FilePath, status);
        return status;
    }

    // Initialize MD5
    md5_init(&state);

    // Read the file and hash the data
    while (NT_SUCCESS(status)) {
        RtlZeroMemory(readBuffer, sizeof(readBuffer));
        status = ZwReadFile(fileHandle, NULL, NULL, NULL, &ioStatusBlock, readBuffer, sizeof(readBuffer), NULL, NULL);
        if (NT_SUCCESS(status) || status == STATUS_END_OF_FILE) {
            md5_append(&state, (const md5_byte_t*)readBuffer, ioStatusBlock.Information);
            if (status == STATUS_END_OF_FILE) {
                break;
            }
        }
        else {
            DbgPrintEx(0, 0, "Failed to read file. Status: 0x%08X\n", status);
            break;
        }
    }

    // Finalize MD5
    md5_finish(&state, hash);

    // Convert MD5 hash to a hex string
    for (int i = 0; i < 16; ++i) {
        sprintf(&MD5HashBuffer[i * 2], "%02X", hash[i]);
    }
    MD5HashBuffer[32] = '\0';

    // Clean up
    ZwClose(fileHandle);
    return STATUS_SUCCESS;
}

CHAR ToLower(CHAR c) {
    if (c >= 'A' && c <= 'Z') {
        return c + ('a' - 'A');
    }
    return c;
}

ULONG StringLength(const CHAR* str) {
    ULONG length = 0;
    while (str[length] != '\0') {
        length++;
    }
    return length;
}

NTSTATUS CompareHashes(PUNICODE_STRING fullPath) {
    CHAR md5Hash[33] = { 0 };

    NTSTATUS status = ComputeFileMD5Hash(fullPath, md5Hash, sizeof(md5Hash));

    if (!NT_SUCCESS(status)) {
        return STATUS_HASH_NOT_PRESENT;
    }

    char md5ServerHash[33] = { 0 };
    if (!NT_SUCCESS(GetDriverIntegrity(md5ServerHash, sizeof(md5ServerHash)))) {
        return STATUS_NETWORK_UNREACHABLE;
    }

    md5Hash[32] = '\0';
    md5ServerHash[32] = '\0';

    char* hashStart = md5ServerHash;
    while (*hashStart == '\r' || *hashStart == '\n' || *hashStart == ' ') {
        hashStart++;
    }

    ULONG hashLength = StringLength(md5Hash);
    ULONG serverHashLength = StringLength(hashStart);

    if (hashLength != serverHashLength) {
        return STATUS_INVALID_PARAMETER;
    }

    BOOLEAN hashesMatch = TRUE;
    for (int i = 0; i < 32; i++) {
        if (ToLower(md5Hash[i]) != ToLower(hashStart[i])) {
            hashesMatch = FALSE;
            break;
        }
    }

    if (!hashesMatch) {
        return STATUS_HASH_NOT_SUPPORTED;
    }

    DbgPrintEx(0, 0, "disk hash: %s\n", md5Hash);
    DbgPrintEx(0, 0, "Server Hash: %s\n", md5ServerHash);

    return STATUS_SUCCESS;
}



extern "C"
NTSTATUS DriverEntry(PDRIVER_OBJECT pDriverObject, PUNICODE_STRING pRegistryPath) {
    UNREFERENCED_PARAMETER(pRegistryPath);

    pDriverObject->DriverUnload = CleanupDriver;
    gDriverObject = pDriverObject;
    /*RtlInitUnicodeString(&g_DeviceName, L"\\Device\\GlobalVistaVentures");
    RtlInitUnicodeString(&g_DosName, L"\\DosDevices\\GlobalVistaVentures");

    NTSTATUS status = IoCreateDevice(
        pDriverObject,
        0,
        &g_DeviceName,
        FILE_DEVICE_UNKNOWN,
        FILE_DEVICE_SECURE_OPEN,
        FALSE,
        &g_DeviceObject);
        
    if (!NT_SUCCESS(status)) {
        return status;
    }

    NTSTATUS Status = IoCreateSymbolicLink(&g_DosName, &g_DeviceName);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(g_DeviceObject);
        return status;
    }*/

    pDriverObject->MajorFunction[IRP_MJ_CREATE] = MyDriverCreateClose;
    pDriverObject->MajorFunction[IRP_MJ_CLOSE] = MyDriverCreateClose;
    pDriverObject->MajorFunction[IRP_MJ_CLEANUP] = MyDriverCreateClose;

    //g_DeviceObject->Flags |= DO_DIRECT_IO;
    //g_DeviceObject->Flags &= ~DO_DEVICE_INITIALIZING;


    UNICODE_STRING valueName = RTL_CONSTANT_STRING(L"RT");
    UNICODE_STRING ImagePath = RTL_CONSTANT_STRING(L"ImagePath");
    RtlInitUnicodeString(&gRefreshToken, NULL);
    RtlInitUnicodeString(&gDriverFilePath, NULL);
    DbgPrintEx(0, 0, "Here2\n");
    NTSTATUS status = ReadRegistrySubKeyRT(pRegistryPath, &valueName, &gRefreshToken);

    if (NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "RT value: %wZ\n", &gRefreshToken);
        ExFreePoolWithTag(gRefreshToken.Buffer, 'ValT');
    }
    else {
        DbgPrintEx(0, 0, "Failed to read RT value. Status: 0x%08X\n", status);
        return status;
    }

    UNICODE_STRING fullPath;
    DbgPrintEx(0, 0, "Here3\n");
    status = ReadRegistrySubKeyRT(pRegistryPath, &ImagePath, &gDriverFilePath);

    if (NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "ImagePath value: %wZ\n", &gDriverFilePath);
        DbgPrintEx(0, 0, "Here4\n");
        status = PrependSystemRootToPath(&gDriverFilePath, &fullPath);
        if (NT_SUCCESS(status)) {
            DbgPrintEx(0, 0, "Full file path: %wZ\n", &fullPath);
            ExFreePoolWithTag(fullPath.Buffer, 'Path');
        }
        else {
            DbgPrintEx(0, 0, "Failed to prepend \\SystemRoot\\. Status: 0x%08X\n", status);
            return status;
        }

        ExFreePoolWithTag(gDriverFilePath.Buffer, 'ValT');
    }
    else {
        DbgPrintEx(0, 0, "Failed to read ImagePath value. Status: 0x%08X\n", status);
        return status;
    }
    DbgPrintEx(0, 0, "Here5\n");
    status = ConvertUnicodeToAnsi(gRefreshToken, gAnsiRefreshToken, sizeof(gAnsiRefreshToken));
    if (!NT_SUCCESS(status)) {
        DbgPrintEx(0, 0, "Failed to convert unicode to ansi\n\n");
        return status;
    }
    DbgPrintEx(0, 0, "Here6\n");
    if (!NT_SUCCESS(status = CompareHashes(&fullPath))) {
        return status;
    }
    else {
        DbgPrintEx(0, 0, "Hashes match!\n\n");
    }
    DbgPrintEx(0, 0, "Here7\n");
    if (!NT_SUCCESS(status = PsCreateSystemThread(&gRefreshThread, NULL, NULL, NULL, NULL, (PKSTART_ROUTINE)RefreshTokenThread, NULL))) {
        DbgPrintEx(0, 0, "Failed to create thread\n\n");
        return status;
    }
    else {
        DbgPrintEx(0, 0, "Creating refresh token!\n\n");
        if (!NT_SUCCESS(Spoofer::SpoofEverything())) {
            CleanupDriver(pDriverObject);
            return STATUS_UNSUCCESSFUL;
        }

    }

    return STATUS_SUCCESS;
}