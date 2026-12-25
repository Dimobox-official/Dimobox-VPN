package org.dimobox.dimogram;
import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import java.io.*;
public final class MediaFiles extends ContentProvider {
 public boolean onCreate(){return true;}
 public static Uri uri(String name){return Uri.parse("content://org.dimobox.dimogram.files/"+name);}
 public String getType(Uri u){return u.toString().endsWith(".jpg")?"image/jpeg":"application/octet-stream";}
 public ParcelFileDescriptor openFile(Uri u,String mode)throws FileNotFoundException{
  String name=u.getLastPathSegment();
  if(name==null||!uri(name).equals(u)||!name.matches("camera-[0-9]+[.]jpg|view-[0-9]+[.]dat"))throw new FileNotFoundException();
  File f=new File(getContext().getCacheDir(),name);
  if(!f.isFile())throw new FileNotFoundException();
  int flags=ParcelFileDescriptor.MODE_READ_ONLY;
  if(mode.contains("w")){
    if(!name.startsWith("camera-"))throw new FileNotFoundException();
    flags=ParcelFileDescriptor.MODE_READ_WRITE|ParcelFileDescriptor.MODE_TRUNCATE;
  }
  return ParcelFileDescriptor.open(f,flags);
 }
 public int delete(Uri u,String s,String[] a){return 0;}
 public Uri insert(Uri u,ContentValues v){return null;}
 public int update(Uri u,ContentValues v,String s,String[] a){return 0;}
 public Cursor query(Uri u,String[] p,String w,String[] a,String o){return null;}
}
