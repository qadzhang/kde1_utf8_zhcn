//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <iostream>
#include <errno.h>

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#if defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
#include <pulse/simple.h>
#include <pulse/error.h>   /* [KDE1 Revival 2026] pa_strerror：连接失败原因文本 */
#include <time.h>         /* [KDE1 Revival 2026] 连接失败退避计时 */

#else// defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)

// Linux/OSS includes
#ifdef __linux__
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/soundcard.h>  // Here UNIX_SOUND_SYSTEM gets defined
#define OSS_AUDIO
#endif

// FreeBSD includes
#ifdef __FreeBSD__
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/soundcard.h>  // Here UNIX_SOUND_SYSTEM gets defined
#define OSS_AUDIO
#endif

// NetBSD includes
#ifdef __NetBSD__
#include <fcntl.h>
#include "sys/ioctl.h"
#include <sys/types.h>
#include <soundcard.h>
#define OSS_AUDIO
#endif

// UnixWare includes
#ifdef _UNIXWARE
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/soundcard.h>
#define OSS_AUDIO
#endif

#endif// defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)

#include "maudio.h"
#include "sample.h"
#include "io_oss.h"

extern int          BUFFSIZE;   // Crap! Must be out into AudioSample class

#if defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
/* [KDE1 Revival 2026] 音频服务器连接失败后的重试退避（秒），见 AudioDev::grab */
#define PA_RETRY_BACKOFF 5
#endif



AudioDev::AudioDev(int devnum)
{
  opened=false;
  /* [KDE1 Revival 2026] audiodev / ParamsChanged 原先未初始化：grab() 第一行就读
   * ParamsChanged 决定是否 release()；原 PulseAudio 分支之后还落入 `if (audiodev == -1)`
   * 读 audiodev（垃圾值恰为 -1 时被误判为「设备打不开」）——都是读未初始化成员。
   * audiodev=-1 表示「无设备句柄」，与 OSS 分支失败路径的取值一致 */
  audiodev = -1;
  ParamsChanged = false;
  char textDevDSP[]="/dev/dsp";
  int  lenDevDSP = strlen(textDevDSP);

  bit_p_spl = 0; // This forces setting parameter new in "grab"

  if ( devnum > 10 || devnum<=0 ) {
    // Illegal or default device number: Use default DSP
    devname = new char[lenDevDSP+1];
    strcpy(devname,textDevDSP);  // Yields "/dev/dsp"
  }
  else {
    // Yields "/dev/dspX", with X in [0..9].
    devname = new char[lenDevDSP+2];
    strcpy(devname,textDevDSP);
    devname[lenDevDSP] = char('0'+(unsigned char)devnum -1);
    devname[lenDevDSP+1] = 0; // 0-termination of string
  }

 
  // Adding a quick hack. Trying out what happens if I feed OSS with
  // Zero-Data when idle. Is OSS perhaps happy then?!?
  silence8 = new char[BUFFER_MAX];
  silence16= new char[BUFFER_MAX];
  for (int i=0; i<BUFFER_MAX; i+=2) {
    silence8[i] = 0x80; silence8[i+1] = 0x80;   // 0x80
    silence16[i]= 0x00; silence16[i+1]= 0x00;   // 0x00
  }

#if defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
  pa_conn = NULL;
#endif
}

void AudioDev::setBugs(int bugs)
{
  BugFlags = bugs;
}


bool AudioDev::grab(bool probeOnly)
{
  if (ParamsChanged) {
    // When playback parameters are changed with setParams(), we have to
    // re-open the device.
    release();
  }
    
  if (!opened) {
      /* Open audio device non-blocking! */
#ifdef OSS_AUDIO
      audiodev=open(devname, O_WRONLY, 0 /* O_NONBLOCK */);
#elif defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
      if (probeOnly) {
          return true; // so sue me
      }

      /* ┌─ What : 连接 PulseAudio/PipeWire 音频服务器并检查结果
       * │  Why  : 原实现忽略 pa_simple_new 的返回值：会话里没有可达的音频服务器
       * │        （最小系统、startx 无用户会话管理、沙箱未起 pipewire）时它返回
       * │        NULL，却照样置 opened=true；随后 Write() 把 NULL 传给
       * │        pa_simple_write，libpulse 的 pa_assert 失败直接 abort——maudio 崩溃、
       * │        kaudioserver 收 SIGCHLD 后退出，本会话再无音效。启动探测
       * │        grab(true) 在此分支恒返回 true，故障被掩盖到第一声音效才爆。
       * │  Who  : AudioDev::grab ← maudio 首次播放（已 setParams）
       * │  When : opened 为 false 时每次 grab 调用一次
       * │  Where: io_oss.cpp（PulseAudio 构建分支）
       * │  How  : 伪代码：
       *            1. 组样本规格（与原逻辑相同）
       *            2. pa_conn = pa_simple_new(..., &pa_error)
       *            3. pa_conn 为空 → 报错（含 pa_strerror 文本）、opened 保持 false、
       *               返回 false（maudio 据此置 STOP_MEDIA，下一声音效再试）
       *            4. 成功 → opened = true、返回 true；本分支自行了结，不再落入
       *               下方 OSS 的 audiodev 检查（那是 /dev/dsp 语义，与 PA 无关） */
      pa_sample_spec ss;
      ss.rate = frequency;
      ss.channels = stereo ? 2 : 1;
      switch(bit_p_spl) {
      case 32:
          ss.format = PA_SAMPLE_S32LE;
          break;
      case 24:
          ss.format = PA_SAMPLE_S24_32LE;
          break;
      case 16:
          ss.format = PA_SAMPLE_S16LE;
          break;
      case 8:
          ss.format = PA_SAMPLE_U8;
          break;
      default:
          std::cerr << "unhandled bpp " << bit_p_spl << std::endl;
          ss.format = PA_SAMPLE_U8;
          break;
      }

      /* 失败退避：上次连接失败后 PA_RETRY_BACKOFF 秒内不再重试（否则每一声音效都
       * 触发一次 pa_simple_new，libpulse 可能每次都去 autospawn 守护进程而阻塞 maudio） */
      static time_t pa_last_fail = 0;
      if (pa_last_fail && time(NULL) - pa_last_fail < PA_RETRY_BACKOFF)
          return false;
      int pa_error = 0;
      pa_conn = pa_simple_new(
                  NULL,               // Use the default server.
                  "MAudio",           // Our application's name.
                  PA_STREAM_PLAYBACK,
                  NULL,               // Use the default device.
                  "Notications",      // Description of our stream.
                  &ss,                // Our sample format.
                  NULL,               // Use default channel map
                  NULL,               // Use default buffering attributes.
                  &pa_error           // 记录失败原因
                  );
      ParamsChanged=false;
      if (!pa_conn) {
          opened = false;
          pa_last_fail = time(NULL);
          std::cerr << "maudio: 无法连接音频服务器（PulseAudio/PipeWire）："
                    << pa_strerror(pa_error) << "\n";
          return false;
      }
      opened = true;
      pa_last_fail = 0;
      return true;

#else
      audiodev=-1; // fail!
#endif 
     if (audiodev == -1 ) {
       if ( errno != EBUSY ) {
	 // Tell the user something has gone wrong.
	 // But don't tell him the device is busy, he already
	 // should know this.
           std::cerr << "maudio: Cannot open audio device.\n";
         return false;
       }
       else {
	 // errno == EBUSY
	 if ( probeOnly )
	   return true; // OK, the device *could* be opened
	 else
	   return false; // No, the device can not be opened NOW
       }
     }

     // We only get here, if the device If the device could NOT be opened

     if (probeOnly) {
       // If we only wanted to probe for the device, close it and return here
       close(audiodev);
       return true;
     }
     else {
       /*
	* Now set sample format, then channels, then speed. It is important to follow this
	* scheme. See OSS documentation for more info.
	*/
#ifdef OSS_AUDIO
       
       // Set fragments
       int arg;
       if (bit_p_spl==8)
	 arg = 0x00100000; // 0xMMMMSSSS;
       else
	 arg = 0x00200000; //

       // now calc count=ld(BUFFSIZE);
       int tmp   = BUFFSIZE;
       int count = 0;
       while (tmp>1) {
	 tmp /=2;
	 count++;
       }
       arg |= count;

       if (ioctl(audiodev, SNDCTL_DSP_SETFRAGMENT, &arg)) {
	 release();
	 return false;
       }

       int Param;  /* For calling ioctl() */
       Param= bit_p_spl ; ioctl(audiodev, SNDCTL_DSP_SAMPLESIZE , &Param);
       Param= stereo    ; ioctl(audiodev, SNDCTL_DSP_STEREO     , &Param);
       Param= frequency ; ioctl(audiodev, SNDCTL_DSP_SPEED      , &Param);
#endif
       ParamsChanged=false;
       opened = true;
     }
  }
  return opened;
}

bool AudioDev::release()
{
#if defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
  if (pa_conn) pa_simple_free(pa_conn);
  pa_conn = NULL;
#else
  if (opened) {
//  if ( BugFlags & CLOSELOOSE_BUG)
//  Loose data on close? Then sync before close

    sync(); // Always sync() on close. I am fed up with OSS-Bug compatibility mode :-(
    close(audiodev);
  }
#endif
  opened=false;

  return true;
}

bool AudioDev::reset()
{
  if (opened)
    {
#ifdef DEBUG
      std::cerr << "RESET!\n";
#endif

#ifdef OSS_AUDIO
      sync();
      return( ioctl(audiodev, SNDCTL_DSP_RESET, 0) );
#elif defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
    /* [KDE1 Revival 2026] pa_conn 判空：opened 为 true 时 pa_conn 必非空（grab 只在
     * 连接成功后置 opened），此处为防御——NULL 传给 pa_simple_* 会触发 libpulse 断言 abort */
    if (!pa_conn) return false;
    return pa_simple_flush(pa_conn, NULL) == 0;
#else
      return(true);
#endif
    }
  else
    return true;
}

bool AudioDev::sync()
{
  if (opened)
    {
#ifdef DEBUG
      std::cerr << "SYNC!\n";
#endif
#ifdef OSS_AUDIO
      return( ioctl(audiodev, SNDCTL_DSP_SYNC, 0) );
#elif defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
      if (!pa_conn) return false;   /* [KDE1 Revival 2026] 同 reset()：判空防御 */
      return pa_simple_drain(pa_conn, NULL) == 0;
#else
      return(true);
#endif
    }
  else
    return true;
}

bool AudioDev::pause()
{
  if (opened) {

#ifdef OSS_AUDIO
    if( (BugFlags&POST_BUG) == true )
      // Do not use POST if POST is buggy
      return true;
    else
      return( ioctl(audiodev, SNDCTL_DSP_POST, 0) );
#else
    return true;
#endif
  }
  else
    return true;
}

void AudioDev::setParams(int8 Bit_p_spl, bool Stereo, uint32 Freq, int8 Channels)
{
  // See if any params were changed since the last call. If yes, then we have
  // to setup the sound device in AudioDev::grab()
  ParamsChanged = (    (bit_p_spl != Bit_p_spl)
		    || (stereo    != Stereo   )
		    || (frequency != Freq     )
		    || (channels  != Channels ));

  bit_p_spl = Bit_p_spl;
  stereo    = Stereo;
  frequency = Freq;
  channels  = Channels;
}

int AudioDev::Write(char *data, uint32 num)
{
#ifdef OSS_AUDIO
  return ( write(audiodev, data, num) );
#elif defined(ENABLE_COMPAT) && defined(ENABLE_PULSE)
  /* [KDE1 Revival 2026] pa_conn 判空：NULL 传给 pa_simple_write 会触发 libpulse 的
   * pa_assert 直接 abort 进程（maudio 崩溃 → kaudioserver 退出 → 本会话再无音效）。
   * 无连接时按「写失败」返回 -1（errno=EBADF），与 OSS 下设备无效的语义一致 */
  if (!pa_conn) { errno = EBADF; return -1; }
  return ( pa_simple_write(pa_conn, data, num, &errno) );
#else
  char *dummy = data;  // remove warnings on unsupported systems
  data = dummy;        // remove warnings on unsupported systems
  return 1;
#endif
}

int AudioDev::emitSilence()
{
  if (!opened) {
    return 0;
  }

#ifdef OSS_AUDIO
  audio_buf_info ABI;
  ioctl(audiodev,SNDCTL_DSP_GETOSPACE, &ABI);
  int bytesLeft = ABI.bytes;
  int emittedBytes = 0;
  while (bytesLeft >= BUFFSIZE)
    {
      bytesLeft -= BUFFSIZE;
      // Emit silence, if there may be sound underrun
#ifdef DEBUG
      std::cerr  << "FreeFrags =" << ABI.fragments << '\n';
      std::cerr  << "Bytes left=" << bytesLeft << '\n';
#endif
      if (bit_p_spl == 8)
	emittedBytes += write(audiodev, silence8, BUFFSIZE );
      else
	emittedBytes += write(audiodev, silence16, BUFFSIZE );
    }
  return emittedBytes;
#else
  return 0;
#endif
}
