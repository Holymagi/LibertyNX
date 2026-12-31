# MakeIcon.ps1 <source picture> <output.jpg>
# Scales a picture to the 256x256 baseline JPEG that an NRO needs

param([Parameter(Mandatory)][string]$Source, [Parameter(Mandatory)][string]$Output)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$size = 256
$picture = [Drawing.Image]::FromFile($Source)
$icon = New-Object Drawing.Bitmap $size, $size, ([Drawing.Imaging.PixelFormat]::Format24bppRgb)
$graphics = [Drawing.Graphics]::FromImage($icon)
try {
    $graphics.InterpolationMode = 'HighQualityBicubic'
    $graphics.PixelOffsetMode = 'HighQuality'
    $graphics.CompositingQuality = 'HighQuality'
    # without this the edges get mixed with black
    $attributes = New-Object Drawing.Imaging.ImageAttributes
    $attributes.SetWrapMode('TileFlipXY')
    $area = New-Object Drawing.Rectangle 0, 0, $size, $size
    $graphics.DrawImage($picture, $area, 0, 0, $picture.Width, $picture.Height, 'Pixel', $attributes)

    $jpeg = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
    $options = New-Object Drawing.Imaging.EncoderParameters 1
    $options.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), ([long]95)
    $icon.Save($Output, $jpeg, $options)
} finally {
    $graphics.Dispose()
    $icon.Dispose()
    $picture.Dispose()
}
