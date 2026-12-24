using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Drawing2D;
class Art {
 static Color C(string s){return ColorTranslator.FromHtml("#"+s);}
 static GraphicsPath Rect(int x,int y,int w,int h,int r){
 var p=new GraphicsPath();int d=2*r;p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();return p;}
 static bool connected;
 static void Mark(Graphics g){
 var shape=new GraphicsPath();
 shape.AddLine(5,16,60,2);shape.AddLine(60,2,115,16);
 shape.AddBezier(115,16,115,74,108,90,60,118);
 shape.AddBezier(60,118,12,90,5,74,5,16);shape.CloseFigure();
 g.FillPath(new LinearGradientBrush(new Point(18,9),new Point(98,112),C(connected?"04ad83":"144278"),C(connected?"025945":"051329")),shape);
 g.DrawPath(new Pen(C("37e3df"),5),shape);
 var d=new GraphicsPath();d.AddLine(28,26,58,26);
 d.AddBezier(58,26,109,26,109,90,58,90);d.AddLine(58,90,28,90);d.CloseFigure();
 g.FillPath(new LinearGradientBrush(new Point(48,22),new Point(54,91),C("f0ffff"),C("42f7d8")),d);
 var key=new SolidBrush(C("0a254b"));
 g.FillEllipse(key,45,38,27,27);g.FillPolygon(key,new Point[]{new Point(53,53),new Point(64,53),new Point(69,78),new Point(48,78)});
 }
 static Bitmap IconImage(int n){var b=new Bitmap(n,n);using(var g=Graphics.FromImage(b)){g.SmoothingMode=SmoothingMode.AntiAlias;g.ScaleTransform(n/120f,n/120f);
 Mark(g);}return b;}
 static void Main(){
 using(var preview=IconImage(512))preview.Save("../../mark.png",ImageFormat.Png);
 using(var tiny=IconImage(16))tiny.Save("../../tiny.png",ImageFormat.Png);
 int[] dims={16,24,32,48,64,128};
 for(int state=0;state<2;state++){connected=state==1;
 using(var w=new BinaryWriter(File.Create(connected?"active.ico":"dimobox-vpn.ico"))){w.Write((short)0);w.Write((short)1);w.Write((short)dims.Length);int o=6+16*dims.Length;
 foreach(int n in dims){int k=40+4*n*n+4*((n+31)/32)*n;w.Write((byte)n);w.Write((byte)n);w.Write((short)0);w.Write((short)1);w.Write((short)32);w.Write(k);w.Write(o);o+=k;}
 foreach(int n in dims){using(var b=IconImage(n)){w.Write(40);w.Write(n);w.Write(n*2);w.Write((short)1);w.Write((short)32);w.Write(new byte[24]);for(int y=n-1;y>=0;y--)for(int x=0;x<n;x++)w.Write(b.GetPixel(x,y).ToArgb());
 for(int y=n-1;y>=0;y--)for(int x=0;x<32*((n+31)/32);x+=8){byte v=0;for(int t=0;t<8;t++)if(x+t<n&&b.GetPixel(x+t,y).A<20)v|=(byte)(128>>t);w.Write(v);}}}}
 } connected=false;
 using(var b=new Bitmap(620,424,PixelFormat.Format24bppRgb))using(var g=Graphics.FromImage(b)){
 g.SmoothingMode=SmoothingMode.AntiAlias;
 g.FillRectangle(new LinearGradientBrush(new Point(0,0),new Point(620,424),C("102743"),C("080f20")),0,0,620,424);
 for(int i=0;i<100;i++){double a=i/100.0;g.DrawBezier(new Pen(Color.FromArgb(8+(int)(20*a),30,209,221),1.2f),105,130+i,260,-110+i,326,160-i,637,-15+i);}
 var s=g.Save();g.TranslateTransform(14,6);g.ScaleTransform(.48f,.48f);Mark(g);g.Restore(s);
 for(int i=0;i<5;i++){int x=i==0?14:i==1?390:14+200*(i-2),y=i<2?70:310,ww=i==0?366:i==1?216:192;
 using(var p=Rect(x,y,ww,i<2?230:70,15)){g.FillPath(new LinearGradientBrush(new Point(x,y),new Point(x+ww,y+(i<2?230:70)),C("183450"),C("101f36")),p);g.DrawPath(new Pen(C("2a4663")),p);}}
 b.Save("sky.bmp",ImageFormat.Bmp);}
 }
}






