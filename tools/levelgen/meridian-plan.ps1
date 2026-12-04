param([string]$Output='../../../meridian-tower/meridian-layout.png')
Add-Type -AssemblyName System.Drawing
$bmp=[Drawing.Bitmap]::new(1100,680)
$g=[Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode='AntiAlias'
$g.Clear([Drawing.ColorTranslator]::FromHtml('#101c26'))
$font=[Drawing.Font]::new('Segoe UI',11)
$small=[Drawing.Font]::new('Segoe UI',9)
$title=[Drawing.Font]::new('Segoe UI',24,[Drawing.FontStyle]::Bold)
$white=[Drawing.Brushes]::White
$g.DrawString('MERIDIAN TOWER',$title,$white,35,20)
$g.DrawString('Night infiltration | one main route, one records loop, one boardroom offshoot',$font,$white,36,64)
$g.DrawString('GROUND FLOOR',$font,$white,55,102)
$g.DrawString('EXECUTIVE FLOOR  +4 m',$font,$white,570,102)
$rooms=@(
 @(18,3,18,9,0,'Entrance','#3d5364'),@(18,12,18,12,0,'Reception','#a39271'),
 @(18,24,6,10,0,'Hall','#416d8e'),@(24,24,16,10,0,'Staff offices','#416d8e'),
 @(24,34,16,10,0,'Accounts','#416d8e'),@(40,26,6,16,0,'Files','#806c91'),
 @(24,44,6,12,0,'Stairs','#96763f'),@(24,56,6,5,1,'Upper','#96763f'),
 @(24,61,16,13,1,'Executive offices','#79584a'),@(40,61,12,13,1,'Boardroom','#806c91'),
 @(24,74,20,14,1,'Sky garden','#427b5b'),@(24,88,20,4,1,'Antechamber','#a39271'),
 @(24,92,20,16,1,'Director / TARGET','#79584a'))
foreach($r in $rooms){
 $base=if($r[4]){570}else{55};$zbase=if($r[4]){56}else{3}
 $x=$base+($r[0]-18)*9;$y=140+($r[1]-$zbase)*9;$w=$r[2]*9;$h=$r[3]*9
 $brush=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($r[6]))
 $g.FillRectangle($brush,$x,$y,$w,$h);$g.DrawRectangle([Drawing.Pens]::White,$x,$y,$w,$h)
 $g.DrawString($r[5],$small,$white,[Drawing.RectangleF]::new($x+5,$y+7,$w-8,$h-8))
 $brush.Dispose()
}
$gap=[Drawing.Pen]::new([Drawing.Color]::FromArgb(230,255,206,87),5)
$links=@(@(25,12,29,12,0),@(20,24,23,24,0),@(24,27,24,30,0),@(29,34,32,34,0),
 @(40,28,40,31,0),@(40,37,40,40,0),@(25,44,29,44,0),@(25,61,29,61,1),
 @(40,66,40,69,1),@(33,74,37,74,1),@(29,88,33,88,1),@(35,92,39,92,1))
foreach($p in $links){
 $base=if($p[4]){570}else{55};$zbase=if($p[4]){56}else{3}
 $g.DrawLine($gap,($base+($p[0]-18)*9),(140+($p[1]-$zbase)*9),($base+($p[2]-18)*9),(140+($p[3]-$zbase)*9))
}
$g.DrawString('Gold marks doorways',$small,$white,360,595)
$g.DrawString('Records reconnects staff offices to Accounts.',$font,$white,55,635)
$g.DrawString('Boardroom is optional; garden leads to the target.',$font,$white,570,635)
$bmp.Save([IO.Path]::GetFullPath($Output),[Drawing.Imaging.ImageFormat]::Png)
$g.Dispose();$bmp.Dispose()
