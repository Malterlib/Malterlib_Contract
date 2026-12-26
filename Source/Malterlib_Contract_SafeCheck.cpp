// Copyright © Unbroken AB
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#if DMibEnableSafeCheck > 0

constinit NMib::NThread::CLowLevelLockAggregate g_LastSafeCheckLock = {DAggregateInit};
int32 g_LastSafeCheckLine = 0;
ch8 g_LastSafeCheckFile[1024] = {0};
ch8 g_LastSafeCheckExpression[1024] = {0};
ch8 g_LastSafeCheckMessage[1024] = {0};
bool g_bLastSafeCheckValid = false;

#endif

namespace NMib::NContract
{
#if DMibEnableSafeCheck > 0

	namespace
	{
		struct CSafeCheckThrowsExcetionThreadLocal
		{
			CSafeCheckThrowsExcetionThreadLocal() = default;
			CSafeCheckThrowsExcetionThreadLocal(CSafeCheckThrowsExcetionThreadLocal const &_Other);

			NAtomic::TCAtomic<bool> m_bThrowsException;
		};

		CSafeCheckThrowsExcetionThreadLocal::CSafeCheckThrowsExcetionThreadLocal(CSafeCheckThrowsExcetionThreadLocal const &_Other)
			: m_bThrowsException(_Other.m_bThrowsException.f_Load())
		{
		}
	}

	constinit NStorage::TCAggregate<NThread::TCThreadLocal<CSafeCheckThrowsExcetionThreadLocal, NMemory::CAllocator_NonTrackedHeap, NThread::EThreadLocalFlag_Inherit>, 64>
		g_SafeCheckThrowsException = {DAggregateInit}
	;

	bool fg_MibSafeCheckSetThrowsException(bool _bThrowsException)
	{
		auto &ThreadLocal = **g_SafeCheckThrowsException;
		bool bOld = ThreadLocal.m_bThrowsException.f_Load();
		ThreadLocal.m_bThrowsException = _bThrowsException;
		return bOld;
	}

	NStr::CStrNonTracked fg_GetLastSafeCheckMessageLockHeld()
	{
		if (g_bLastSafeCheckValid)
		{
			if (*g_LastSafeCheckMessage)
			{
				return NStr::CStrNonTracked::CFormat("{}({}): SafeCheck failed: {} '{}'" DMibNewLine)
					<< g_LastSafeCheckFile
					<< g_LastSafeCheckLine
					<< g_LastSafeCheckExpression
					<< g_LastSafeCheckMessage
				;
			}
			else
				return NStr::CStrNonTracked::CFormat("{}({}): SafeCheck failed: {}" DMibNewLine) << g_LastSafeCheckFile << g_LastSafeCheckLine << g_LastSafeCheckExpression;
		}
		return NStr::CStrNonTracked();
	}

	inline_never bool fg_MibSafeCheck(DMibStaticStorage ch8 const * const _pFile, int32 _Line, ch8 const *_pExpression, ch8 const *_pMessage) function_does_not_return_analyzer
	{
		if (!g_SafeCheckThrowsException.f_WasDestructed() && (**g_SafeCheckThrowsException).m_bThrowsException.f_Load(NAtomic::gc_MemoryOrder_Relaxed))
		{
			NStr::CStrNonTracked Message;
			if (*_pMessage)
				Message = NStr::CStrNonTracked::CFormat("{} '{}'") << _pExpression << _pMessage;
			else
				Message = NStr::CStrNonTracked::CFormat("{}") << _pExpression;

			throw NMib::NException::CExceptionSafeCheck(nullptr, _pFile, _Line, "", Message, true);
			return false;
		}
		else
		{
			NStr::CStrNonTracked Message;

			if (*_pMessage)
				Message = NStr::CStrNonTracked::CFormat("SafeCheck failed: {} '{}'") << _pExpression << _pMessage;
			else
				Message = NStr::CStrNonTracked::CFormat("SafeCheck failed: {}") << _pExpression;

			NStr::CStrNonTracked LastSafeCheck;
			{
				DMibLock(g_LastSafeCheckLock);
				g_LastSafeCheckLine = _Line;
				NStr::fg_StrCopy(g_LastSafeCheckFile, _pFile, 1024);
				NStr::fg_StrCopy(g_LastSafeCheckExpression, _pExpression, 1024);
				NStr::fg_StrCopy(g_LastSafeCheckMessage, _pMessage, 1024);
				g_bLastSafeCheckValid = true;
				LastSafeCheck = fg_GetLastSafeCheckMessageLockHeld();
				g_bLastSafeCheckValid = false;
			}

			switch (NSys::fg_Debug_ReportContractFailure(_pFile, _Line, NMisc::fg_FunctionPtrToVoidPtr(&fg_MibSafeCheck), Message))
			{
			case EDebugCheckFailureAction_NotHandled:
			case EDebugCheckFailureAction_Break:
				{
					NStr::CStrNonTracked Message;
					if (*_pMessage)
						Message = NStr::CStrNonTracked::CFormat(DMibPFileLineFormat " SafeCheck failed: {} '{}'" DMibNewLine) << _pFile << _Line << _pExpression << _pMessage;
					else
						Message = NStr::CStrNonTracked::CFormat(DMibPFileLineFormat " SafeCheck failed: {}" DMibNewLine) << _pFile << _Line << _pExpression;
					NSys::fg_DebugOutput(Message.f_GetStr());
					NSys::fg_System_ReportContractViolation(LastSafeCheck);
					{
						DMibLock(g_LastSafeCheckLock);
						g_bLastSafeCheckValid = true;
					}
					return true;
				}
				break;
			case EDebugCheckFailureAction_Abort:
				{
					NSys::fg_System_ExitProcess(211);
				}
				break;
			case EDebugCheckFailureAction_Continue:
				{
				}
				break;
			}
			return false;
		}
	}

	NStr::CStrNonTracked fg_GetLastSafeCheckMessage()
	{
		DMibLock(g_LastSafeCheckLock);
		return fg_GetLastSafeCheckMessageLockHeld();
	}
#endif
}
