//
//  ARKPROCESS -- A subclass of KProcess for providing 'popen'-like
//  capabilities

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __arkprocess_h__
#define __arkprocess_h__
#include <stdio.h>
#include <kprocess.h>

class ArkProcess : public KProcess {
	Q_OBJECT

public:
  ArkProcess();

  /**
     With this method you can start a subprocess and be in contact with it
     through a pipe. comm's value must be Stdout. desc will contain the descriptor of the pipe.
     Returns FALSE (errno set) if the process could not be started: fork failed,
     or the program could not be executed.
  */
  bool startPipe(Communication comm = NoCommunication, FILE **stream = NULL);

  /**
     This is for test ride only
  */
  QStrList &getArguments();

  /**
     returns TRUE if the process is (still) considered to be running
     Note that it's a different implemention. It uses non-blocking wait()
     system call.
  */
  bool isRunning();

  /**
     Waits (without blocking longer than timeout_ms milliseconds) for the child to exit and
     for its exit status to become known. Returns FALSE on timeout.
  */
  bool finish(int timeout_ms = 10000);

  /**
     Exit code of the last run: the code the child passed to exit(), or -1 if it was killed by a
     signal or its status is not (yet) known.
  */
  int exitCode() const;

  /**
     Runs the process synchronously, discards its output and returns TRUE if it exited normally
     with status 0.
  */
  bool runOk();

private:
  /**
     This a modificated version of commSetupDoneP() only for internal use.
  */
  int commSetupDonePPipe();

  bool exited;		/* 这次运行的退出状态已经拿到（在 status 里） */

private slots:
  void slotExited();

};

#endif
