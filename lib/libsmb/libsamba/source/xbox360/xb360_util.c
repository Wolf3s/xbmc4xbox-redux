#include "config.h"
#include "xb360_util.h"

#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <io.h>

static char smb_current_dir[MAX_PATH];

int ftruncate(int fd, long size)
{
	// TODO XODI: Test this on OG Xbox
	return _chsize(fd, size);
}

int putenv(const char* val)
{
	return 0;
}

// TODO XODI: Test this on OG Xbox
char * getenv(const char* val)
{
	return NULL;
}

void SMB_Output(const char* pszFormat, ...)
{
	va_list argList;
	char m_pszBuffer[1024];

	va_start( argList, pszFormat );
	vsprintf( m_pszBuffer, pszFormat, argList );
	OutputDebugString( m_pszBuffer );
	va_end( argList );
}

/*
 * Defines gettimeofday
 *
 * Based on timeval.h by Wu Yongwei
 * gettimeofday is always called by samba with NULL for *tz
 */
#define EPOCHFILETIME (116444736000000000i64)

int gettimeofday(struct timeval *tv, struct timezone *tz)
{
  FILETIME        ft;
  LARGE_INTEGER   li;
  __int64         t;

  if (tv)
  {
      GetSystemTimeAsFileTime(&ft);
      li.LowPart  = ft.dwLowDateTime;
      li.HighPart = ft.dwHighDateTime;
      t  = li.QuadPart;       /* In 100-nanosecond intervals */
      t -= EPOCHFILETIME;     /* Offset to the Epoch time */
      t /= 10;                /* In microseconds */
      tv->tv_sec  = (long)(t / 1000000);
      tv->tv_usec = (long)(t % 1000000);
  }

  return 0;
}

char *smb_getcwd(char *buf, int size) {
	if (buf == NULL) {
		buf = (char *)malloc(size);
	}
	strcpy(buf, smb_current_dir);
	return buf;
}

int smb_chdir(const char *path) {
	if (strlen(path) > MAX_PATH) {
		return -1;
	}
	strcpy(smb_current_dir, path);
	return 0;
}

int strcasecmp(const char *s1, const char *s2)
{
  while (*s1 && *s2 && (tolower(*s1)==tolower(*s2)))
	{
    s1++;
    s2++;
  }
  return (tolower(*s1) - tolower(*s2));
}

int smb_getgid()
{
	return 1;
}

int smb_getuid()
{
	return -1;
}

int smb_getpid()
{
	return -1;
}

void smb_setgid(int id){}
void smb_setuid(int id){}

int waitpid(int pid,int *status, int options)
{
	return 0;
}

int fork()
{
	return 1;
}

struct group *getgrent(void)
{
	return NULL;
}

void setgrent(void){}

void endgrent(void){}

int getgroups(int size, int list[])
{
	return -1;
}

int setgroups(unsigned int size, const int *list)
{
	return -1;
}

struct passwd *getpwent(void)
{
	return NULL;
}

void setpwent(void) {}

void endpwent(void) {}

struct passwd pwd; // TODO: Test this on XODI

char nobody[7] = "nobody";
char guest[6] = "guest";
char empty_password[2];

struct passwd *getpwnam(const char * name)
{
	empty_password[0] = 0;
	pwd.pw_name = malloc(strlen(name)+1);
	strcpy(pwd.pw_name, name);
	pwd.pw_passwd = empty_password;
//	pwd.pw_name = guest;
	return &pwd;
}

struct passwd *getpwuid(uid_t uid)
{
	empty_password[0] = 0;
	pwd.pw_name = nobody;
	pwd.pw_passwd = empty_password;
	return &pwd;
}

struct group *getgrnam(const char *name)
{
	return NULL;
}

struct group *getgrgid(gid_t gid)
{
	return NULL;
}

int random()
{
	BYTE nr[32];
	XNetRandom(&nr, 31);
	return nr;
}