/*
 * Permissions.h
 *
 * For tests that take a file's permissions away to see what is done with one that can't be read: root (as the
 * tests run in CI's container) reads it anyway, unless it gives up the capabilities that let it.
 */

#pragma once

#ifdef __linux__
#  include <linux/capability.h>
#  include <sys/syscall.h>
#  include <unistd.h>
#endif

/**
 * While one is in scope, file permissions apply to this thread, and to threads it starts, even as root: the
 * capabilities that let root past them (CAP_DAC_OVERRIDE, CAP_DAC_READ_SEARCH) are out of its effective set, and
 * are put back after. Anyone else has neither, so it changes nothing for them.
 */
class PermissionsApply
{
  public:
	/** Give up the capabilities that let this thread past file permissions */
	PermissionsApply()
	{
#ifdef __linux__
		__user_cap_header_struct header{_LINUX_CAPABILITY_VERSION_3, 0};
		if (::syscall(SYS_capget, &header, m_held) != 0)
		{
			return;
		}
		__user_cap_data_struct without[_LINUX_CAPABILITY_U32S_3] = {m_held[0], m_held[1]};
		for (const int capability : {CAP_DAC_OVERRIDE, CAP_DAC_READ_SEARCH})
		{
			without[CAP_TO_INDEX(capability)].effective &= ~CAP_TO_MASK(capability);
		}
		m_givenUp = ::syscall(SYS_capset, &header, without) == 0;
#endif
	}

	/** Take back the capabilities given up */
	~PermissionsApply()
	{
#ifdef __linux__
		if (m_givenUp)
		{
			__user_cap_header_struct header{_LINUX_CAPABILITY_VERSION_3, 0};
			::syscall(SYS_capset, &header, m_held);
		}
#endif
	}

	PermissionsApply(const PermissionsApply&) = delete;
	PermissionsApply& operator=(const PermissionsApply&) = delete;

  private:
#ifdef __linux__
	__user_cap_data_struct m_held[_LINUX_CAPABILITY_U32S_3] = {}; //!< The capabilities this thread had
	bool m_givenUp = false;										  //!< Whether they were given up, to be taken back
#endif
};
