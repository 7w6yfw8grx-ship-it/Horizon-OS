#include <Uefi.h>

#include <Guid/FileInfo.h>

#include <Library/BmpSupportLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiApplicationEntryPoint.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#include <Protocol/GraphicsOutput.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>

#define GRAPHICS_BUFFER_SIZE  180
#define SPOKE_COUNT           12

STATIC EFI_GRAPHICS_OUTPUT_BLT_PIXEL GraphicsBuffer[
  GRAPHICS_BUFFER_SIZE * GRAPHICS_BUFFER_SIZE
];

STATIC
VOID
SetPixel (
  IN INTN                           X,
  IN INTN                           Y,
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL  Colour
  )
{
  if (
    (X >= 0) &&
    (X < GRAPHICS_BUFFER_SIZE) &&
    (Y >= 0) &&
    (Y < GRAPHICS_BUFFER_SIZE)
    )
  {
    GraphicsBuffer[
      (Y * GRAPHICS_BUFFER_SIZE) + X
    ] = Colour;
  }
}

STATIC
VOID
ClearGraphicsBuffer (
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL  Colour
  )
{
  UINTN Pixel;

  for (
    Pixel = 0;
    Pixel < GRAPHICS_BUFFER_SIZE * GRAPHICS_BUFFER_SIZE;
    Pixel++
    )
  {
    GraphicsBuffer[Pixel] = Colour;
  }
}

STATIC
VOID
DrawCircle (
  IN INTN                           CentreX,
  IN INTN                           CentreY,
  IN INTN                           Radius,
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL  Colour
  )
{
  INTN X;
  INTN Y;

  for (Y = -Radius; Y <= Radius; Y++)
  {
    for (X = -Radius; X <= Radius; X++)
    {
      if (
        ((X * X) + (Y * Y)) <=
        (Radius * Radius)
        )
      {
        SetPixel(
          CentreX + X,
          CentreY + Y,
          Colour
        );
      }
    }
  }
}

STATIC
VOID
DrawThickLine (
  IN INTN                           StartX,
  IN INTN                           StartY,
  IN INTN                           EndX,
  IN INTN                           EndY,
  IN INTN                           Radius,
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL  Colour
  )
{
  INTN DeltaX;
  INTN DeltaY;
  INTN AbsoluteDeltaX;
  INTN AbsoluteDeltaY;
  INTN Steps;
  INTN Step;
  INTN X;
  INTN Y;

  DeltaX = EndX - StartX;
  DeltaY = EndY - StartY;

  AbsoluteDeltaX =
    (DeltaX >= 0) ? DeltaX : -DeltaX;

  AbsoluteDeltaY =
    (DeltaY >= 0) ? DeltaY : -DeltaY;

  Steps = AbsoluteDeltaX;

  if (AbsoluteDeltaY > Steps)
  {
    Steps = AbsoluteDeltaY;
  }

  if (Steps == 0)
  {
    DrawCircle(
      StartX,
      StartY,
      Radius,
      Colour
    );

    return;
  }

  for (Step = 0; Step <= Steps; Step++)
  {
    X = StartX + ((DeltaX * Step) / Steps);
    Y = StartY + ((DeltaY * Step) / Steps);

    DrawCircle(
      X,
      Y,
      Radius,
      Colour
    );
  }
}

STATIC
EFI_GRAPHICS_OUTPUT_BLT_PIXEL
GetSpinnerColour (
  IN UINTN  Spoke,
  IN UINTN  ActiveSpoke
  )
{
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL Colour;
  UINTN Distance;
  UINT8 Brightness;

  Distance = (
    Spoke +
    SPOKE_COUNT -
    ActiveSpoke
  ) % SPOKE_COUNT;

  switch (Distance)
  {
    case 0:
      Brightness = 255;
      break;

    case 1:
      Brightness = 225;
      break;

    case 2:
      Brightness = 195;
      break;

    case 3:
      Brightness = 165;
      break;

    case 4:
      Brightness = 135;
      break;

    case 5:
      Brightness = 105;
      break;

    default:
      Brightness = 80;
      break;
  }

  Colour.Red      = Brightness;
  Colour.Green    = Brightness;
  Colour.Blue     = Brightness;
  Colour.Reserved = 0;

  return Colour;
}

STATIC
VOID
DrawSpinnerFrame (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL   *Graphics,
  IN UINTN                          DestinationX,
  IN UINTN                          DestinationY,
  IN UINTN                          ActiveSpoke,
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL  Background
  )
{
  STATIC CONST INTN InnerX[SPOKE_COUNT] = {
     90, 112, 128, 134, 128, 112,
     90,  68,  52,  46,  52,  68
  };

  STATIC CONST INTN InnerY[SPOKE_COUNT] = {
     46,  52,  68,  90, 112, 128,
    134, 128, 112,  90,  68,  52
  };

  STATIC CONST INTN OuterX[SPOKE_COUNT] = {
     90, 124, 149, 158, 149, 124,
     90,  56,  31,  22,  31,  56
  };

  STATIC CONST INTN OuterY[SPOKE_COUNT] = {
     22,  31,  56,  90, 124, 149,
    158, 149, 124,  90,  56,  31
  };

  EFI_GRAPHICS_OUTPUT_BLT_PIXEL Colour;
  UINTN Spoke;

  ClearGraphicsBuffer(Background);

  for (Spoke = 0; Spoke < SPOKE_COUNT; Spoke++)
  {
    Colour = GetSpinnerColour(
      Spoke,
      ActiveSpoke
    );

    DrawThickLine(
      InnerX[Spoke],
      InnerY[Spoke],
      OuterX[Spoke],
      OuterY[Spoke],
      7,
      Colour
    );
  }

  Graphics->Blt(
    Graphics,
    GraphicsBuffer,
    EfiBltBufferToVideo,
    0,
    0,
    DestinationX,
    DestinationY,
    GRAPHICS_BUFFER_SIZE,
    GRAPHICS_BUFFER_SIZE,
    GRAPHICS_BUFFER_SIZE *
      sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL)
  );
}

STATIC
EFI_STATUS
LoadFileFromBootVolume (
  IN EFI_HANDLE  ImageHandle,
  IN CHAR16      *FilePath,
  OUT VOID       **FileData,
  OUT UINTN      *FileSize
  )
{
  EFI_STATUS Status;
  EFI_LOADED_IMAGE_PROTOCOL *LoadedImage;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *File;
  EFI_FILE_INFO *FileInfo;
  UINTN FileInfoSize;
  UINTN ReadSize;

  LoadedImage = NULL;
  FileSystem  = NULL;
  Root        = NULL;
  File        = NULL;
  FileInfo    = NULL;

  *FileData = NULL;
  *FileSize = 0;

  Status = gBS->HandleProtocol(
    ImageHandle,
    &gEfiLoadedImageProtocolGuid,
    (VOID **)&LoadedImage
  );

  if (EFI_ERROR(Status))
  {
    return Status;
  }

  Status = gBS->HandleProtocol(
    LoadedImage->DeviceHandle,
    &gEfiSimpleFileSystemProtocolGuid,
    (VOID **)&FileSystem
  );

  if (EFI_ERROR(Status))
  {
    return Status;
  }

  Status = FileSystem->OpenVolume(
    FileSystem,
    &Root
  );

  if (EFI_ERROR(Status))
  {
    return Status;
  }

  Status = Root->Open(
    Root,
    &File,
    FilePath,
    EFI_FILE_MODE_READ,
    0
  );

  if (EFI_ERROR(Status))
  {
    Root->Close(Root);
    return Status;
  }

  FileInfoSize = 0;

  Status = File->GetInfo(
    File,
    &gEfiFileInfoGuid,
    &FileInfoSize,
    NULL
  );

  if (Status != EFI_BUFFER_TOO_SMALL)
  {
    File->Close(File);
    Root->Close(Root);

    return Status;
  }

  FileInfo = AllocatePool(FileInfoSize);

  if (FileInfo == NULL)
  {
    File->Close(File);
    Root->Close(Root);

    return EFI_OUT_OF_RESOURCES;
  }

  Status = File->GetInfo(
    File,
    &gEfiFileInfoGuid,
    &FileInfoSize,
    FileInfo
  );

  if (EFI_ERROR(Status))
  {
    FreePool(FileInfo);
    File->Close(File);
    Root->Close(Root);

    return Status;
  }

  if (FileInfo->FileSize > MAX_UINTN)
  {
    FreePool(FileInfo);
    File->Close(File);
    Root->Close(Root);

    return EFI_BAD_BUFFER_SIZE;
  }

  *FileSize = (UINTN)FileInfo->FileSize;

  FreePool(FileInfo);

  if (*FileSize == 0)
  {
    File->Close(File);
    Root->Close(Root);

    return EFI_LOAD_ERROR;
  }

  *FileData = AllocatePool(*FileSize);

  if (*FileData == NULL)
  {
    File->Close(File);
    Root->Close(Root);

    return EFI_OUT_OF_RESOURCES;
  }

  ReadSize = *FileSize;

  Status = File->Read(
    File,
    &ReadSize,
    *FileData
  );

  File->Close(File);
  Root->Close(Root);

  if (
    EFI_ERROR(Status) ||
    (ReadSize != *FileSize)
    )
  {
    FreePool(*FileData);

    *FileData = NULL;
    *FileSize = 0;

    if (EFI_ERROR(Status))
    {
      return Status;
    }

    return EFI_DEVICE_ERROR;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
DisplayBmpFullScreen (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL  *Graphics,
  IN VOID                          *BmpData,
  IN UINTN                         BmpSize,
  IN UINTN                         ScreenWidth,
  IN UINTN                         ScreenHeight
  )
{
  RETURN_STATUS ReturnStatus;
  EFI_STATUS Status;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *BmpPixels;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *ScaledPixels;
  UINTN BmpPixelsSize;
  UINTN ImageWidth;
  UINTN ImageHeight;
  UINTN PixelCount;
  UINTN X;
  UINTN Y;
  UINTN SourceX;
  UINTN SourceY;

  BmpPixels    = NULL;
  ScaledPixels = NULL;
  BmpPixelsSize = 0;
  ImageWidth    = 0;
  ImageHeight   = 0;

  ReturnStatus = TranslateBmpToGopBlt(
    BmpData,
    BmpSize,
    &BmpPixels,
    &BmpPixelsSize,
    &ImageHeight,
    &ImageWidth
  );

  if (ReturnStatus != RETURN_SUCCESS)
  {
    return (EFI_STATUS)ReturnStatus;
  }

  if (
    (ImageWidth == 0) ||
    (ImageHeight == 0) ||
    (ScreenWidth == 0) ||
    (ScreenHeight == 0)
    )
  {
    FreePool(BmpPixels);
    return EFI_INVALID_PARAMETER;
  }

  if (
    (ScreenWidth > (MAX_UINTN / ScreenHeight)) ||
    (
      (ScreenWidth * ScreenHeight) >
      (MAX_UINTN / sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL))
    )
    )
  {
    FreePool(BmpPixels);
    return EFI_BAD_BUFFER_SIZE;
  }

  PixelCount = ScreenWidth * ScreenHeight;

  ScaledPixels = AllocatePool(
    PixelCount *
    sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL)
  );

  if (ScaledPixels == NULL)
  {
    FreePool(BmpPixels);
    return EFI_OUT_OF_RESOURCES;
  }

  //
  // Scale the 492 x 273 BMP to the current GOP resolution.
  //
  for (Y = 0; Y < ScreenHeight; Y++)
  {
    SourceY = (Y * ImageHeight) / ScreenHeight;

    for (X = 0; X < ScreenWidth; X++)
    {
      SourceX = (X * ImageWidth) / ScreenWidth;

      ScaledPixels[
        (Y * ScreenWidth) + X
      ] =
        BmpPixels[
          (SourceY * ImageWidth) + SourceX
        ];
    }
  }

  Status = Graphics->Blt(
    Graphics,
    ScaledPixels,
    EfiBltBufferToVideo,
    0,
    0,
    0,
    0,
    ScreenWidth,
    ScreenHeight,
    ScreenWidth *
      sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL)
  );

  FreePool(ScaledPixels);
  FreePool(BmpPixels);

  return Status;
}

STATIC
UINTN
GetTextLength (
  IN CONST CHAR16 *Text
  )
{
  UINTN Length;

  Length = 0;

  while (Text[Length] != L'\0')
  {
    Length++;
  }

  return Length;
}

STATIC
VOID
PrintCentered (
  IN EFI_SYSTEM_TABLE  *SystemTable,
  IN UINTN             Row,
  IN CONST CHAR16      *Text
  )
{
  EFI_STATUS Status;
  UINTN Columns;
  UINTN Rows;
  UINTN Length;
  UINTN Column;

  Status = SystemTable->ConOut->QueryMode(
    SystemTable->ConOut,
    SystemTable->ConOut->Mode->Mode,
    &Columns,
    &Rows
  );

  if (EFI_ERROR(Status))
  {
    Print((CHAR16 *)Text);
    return;
  }

  Length = GetTextLength(Text);

  if (Length >= Columns)
  {
    Column = 0;
  }
  else
  {
    Column = (Columns - Length) / 2;
  }

  if (Row >= Rows)
  {
    Row = Rows - 1;
  }

  SystemTable->ConOut->SetCursorPosition(
    SystemTable->ConOut,
    Column,
    Row
  );

  Print((CHAR16 *)Text);
}

STATIC
VOID
DrawUnlockedScreen (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL  *Graphics,
  IN EFI_SYSTEM_TABLE             *SystemTable,
  IN UINTN                        ScreenWidth,
  IN UINTN                        ScreenHeight
  )
{
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL UnlockedBlue;

  UnlockedBlue.Red      = 20;
  UnlockedBlue.Green    = 90;
  UnlockedBlue.Blue     = 180;
  UnlockedBlue.Reserved = 0;

  SystemTable->ConOut->SetAttribute(
    SystemTable->ConOut,
    EFI_WHITE | EFI_BACKGROUND_BLUE
  );

  SystemTable->ConOut->ClearScreen(
    SystemTable->ConOut
  );

  Graphics->Blt(
    Graphics,
    &UnlockedBlue,
    EfiBltVideoFill,
    0,
    0,
    0,
    0,
    ScreenWidth,
    ScreenHeight,
    0
  );

  PrintCentered(
    SystemTable,
    10,
    L"Welcome Ghost"
  );

  PrintCentered(
    SystemTable,
    12,
    L"System Unlocked"
  );

  PrintCentered(
    SystemTable,
    14,
    L"Press Any Key to Exit"
  );

  PrintCentered(
    SystemTable,
    23,
    L"HorizonOS"
  );
}

EFI_STATUS
EFIAPI
UefiMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS Status;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Graphics;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL HorizonBlue;
  EFI_INPUT_KEY Key;

  VOID *WallpaperData;
  UINTN WallpaperSize;

  UINTN ScreenWidth;
  UINTN ScreenHeight;
  UINTN SpinnerX;
  UINTN SpinnerY;
  UINTN Frame;

  WallpaperData = NULL;
  WallpaperSize = 0;

  Status = SystemTable->BootServices->LocateProtocol(
    &gEfiGraphicsOutputProtocolGuid,
    NULL,
    (VOID **)&Graphics
  );

  if (EFI_ERROR(Status))
  {
    SystemTable->ConOut->ClearScreen(
      SystemTable->ConOut
    );

    Print(L"HorizonOS\r\n\r\n");
    Print(
      L"Graphics Output Protocol could not be started.\r\n"
    );

    return Status;
  }

  ScreenWidth =
    Graphics->Mode->Info->HorizontalResolution;

  ScreenHeight =
    Graphics->Mode->Info->VerticalResolution;

  HorizonBlue.Red      = 20;
  HorizonBlue.Green    = 90;
  HorizonBlue.Blue     = 180;
  HorizonBlue.Reserved = 0;

  //
  // Draw the blue boot splash.
  //
  Status = Graphics->Blt(
    Graphics,
    &HorizonBlue,
    EfiBltVideoFill,
    0,
    0,
    0,
    0,
    ScreenWidth,
    ScreenHeight,
    0
  );

  if (EFI_ERROR(Status))
  {
    return Status;
  }

  SpinnerX =
    (ScreenWidth > GRAPHICS_BUFFER_SIZE)
      ? (ScreenWidth - GRAPHICS_BUFFER_SIZE) / 2
      : 0;

  SpinnerY =
    (ScreenHeight > GRAPHICS_BUFFER_SIZE)
      ? (ScreenHeight - GRAPHICS_BUFFER_SIZE) / 2
      : 0;

  //
  // Animate the spinner for approximately ten seconds.
  //
  for (Frame = 0; Frame < 100; Frame++)
  {
    DrawSpinnerFrame(
      Graphics,
      SpinnerX,
      SpinnerY,
      Frame % SPOKE_COUNT,
      HorizonBlue
    );

    SystemTable->BootServices->Stall(
      100000
    );
  }

  //
  // Load the wallpaper from the VHD.
  //
  Status = LoadFileFromBootVolume(
    ImageHandle,
    L"\\HorizonOS\\Graphics\\lockscreen-background.bmp",
    &WallpaperData,
    &WallpaperSize
  );

  if (EFI_ERROR(Status))
  {
    SystemTable->ConOut->SetAttribute(
      SystemTable->ConOut,
      EFI_WHITE | EFI_BACKGROUND_BLACK
    );

    SystemTable->ConOut->ClearScreen(
      SystemTable->ConOut
    );

    Print(L"HorizonOS wallpaper could not be loaded.\r\n");
    Print(L"Status: %r\r\n", Status);

    return Status;
  }

  //
  // Hide the text cursor while the wallpaper is visible.
  //
  SystemTable->ConOut->EnableCursor(
    SystemTable->ConOut,
    FALSE
  );

  Status = DisplayBmpFullScreen(
    Graphics,
    WallpaperData,
    WallpaperSize,
    ScreenWidth,
    ScreenHeight
  );

  FreePool(WallpaperData);
  WallpaperData = NULL;

  if (EFI_ERROR(Status))
  {
    SystemTable->ConOut->EnableCursor(
      SystemTable->ConOut,
      TRUE
    );

    SystemTable->ConOut->SetAttribute(
      SystemTable->ConOut,
      EFI_WHITE | EFI_BACKGROUND_BLACK
    );

    SystemTable->ConOut->ClearScreen(
      SystemTable->ConOut
    );

    Print(L"HorizonOS wallpaper could not be displayed.\r\n");
    Print(L"Status: %r\r\n", Status);

    return Status;
  }

  //
  // Keep the wallpaper displayed until U is pressed.
  //
  while (TRUE)
  {
    Status =
      SystemTable->ConIn->ReadKeyStroke(
        SystemTable->ConIn,
        &Key
      );

    if (!EFI_ERROR(Status))
    {
      if (
        (Key.UnicodeChar == L'u') ||
        (Key.UnicodeChar == L'U')
        )
      {
        break;
      }
    }
  }

  SystemTable->ConOut->EnableCursor(
    SystemTable->ConOut,
    TRUE
  );

  DrawUnlockedScreen(
    Graphics,
    SystemTable,
    ScreenWidth,
    ScreenHeight
  );

  while (
    SystemTable->ConIn->ReadKeyStroke(
      SystemTable->ConIn,
      &Key
    ) != EFI_SUCCESS
    )
  {
  }

  return EFI_SUCCESS;
}