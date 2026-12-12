using System;using System.Runtime.InteropServices;
public static class MsrVirtualPad {
[DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)]static extern uint SDL_AttachVirtualJoystick(IntPtr d);
[DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)]public static extern IntPtr SDL_OpenJoystick(uint id);
[DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)][return:MarshalAs(UnmanagedType.I1)]public static extern bool SDL_SetJoystickVirtualButton(IntPtr j,int b,[MarshalAs(UnmanagedType.I1)]bool down);
[DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)][return:MarshalAs(UnmanagedType.I1)]public static extern bool SDL_SetJoystickVirtualAxis(IntPtr j,int a,short v);
[DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)][return:MarshalAs(UnmanagedType.I1)]public static extern bool SDL_DetachVirtualJoystick(uint id);
[DllImport("SDL3.dll",CallingConvention=CallingConvention.Cdecl)]public static extern void SDL_CloseJoystick(IntPtr p);
public static uint Attach(){var d=Marshal.AllocHGlobal(136);for(int i=0;i<136;i++)Marshal.WriteByte(d,i,0);Marshal.WriteInt32(d,0,136);Marshal.WriteInt16(d,4,1);Marshal.WriteInt16(d,12,6);Marshal.WriteInt16(d,14,15);Marshal.WriteInt32(d,28,32767);Marshal.WriteInt32(d,32,63);var n=Marshal.StringToHGlobalAnsi("Virtual Xbox setup test");Marshal.WriteIntPtr(d,40,n);var id=SDL_AttachVirtualJoystick(d);Marshal.FreeHGlobal(n);Marshal.FreeHGlobal(d);return id;}
}
