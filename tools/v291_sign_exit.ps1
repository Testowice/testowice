# v2.9.1: E-18a (end of town) from the author's E-17a: the same board with a red diagonal stripe, lower left to upper right
param([string]$In, [string]$Out)
Add-Type -AssemblyName System.Drawing
$b = [System.Drawing.Bitmap]::FromFile($In)
$g = [System.Drawing.Graphics]::FromImage($b)
$g.SmoothingMode = 'AntiAlias'
$pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 220, 30, 40)), ($b.Height * 0.075)
$g.DrawLine($pen, $b.Width * 0.07, $b.Height * 0.88, $b.Width * 0.93, $b.Height * 0.12)
$g.Dispose()
$b.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$b.Dispose()
