// Copyright © Unbroken AB
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2006-2009 Jonas Persson
// SPDX-License-Identifier: BSL-1.0

#include "Malterlib_Contract.h"

namespace NMib::NContract
{
#if defined DMibContract_AnyEnabled
	DMibImpErrorClassImplement(CContractException);
	DMibImpErrorClassImplement(CContractException_Require);
	DMibImpErrorClassImplement(CContractException_Ensure);
	DMibImpErrorClassImplement(CContractException_Check);
	DMibImpErrorClassImplement(CContractException_NeverGetHere);
#endif
}

void fg_LogViolation
	(
		NMib::NStr::CStrNonTracked &_String
		, ch8 const *_pType
		, ch8 const *_pFile
		, int32 _Line
		, ch8 const *_pFunction
		, ch8 const *_pVariables
		, ch8 const *_pStatement
		, bool _bCallstack
		, ch8 const *_pClassName = 0
	)
{
	using namespace NMib::NStr;
	_String += CStrNonTracked::CFormat("{} violation:" DMibNewLine) << _pType;
	if (_pStatement)
		_String += CStrNonTracked::CFormat("    Statement:{\n}        {}" DMibNewLine) << _pStatement;
	if (*_pVariables)
		_String += CStrNonTracked::CFormat("    Where:{\n}        {}" DMibNewLine) << _pVariables;
	if (_pClassName)
		_String += CStrNonTracked::CFormat("    Class:{\n}        {}" DMibNewLine) << _pClassName;

	_String += CStrNonTracked::CFormat("    Location:{\n}        Function: {}" DMibNewLine) << _pFunction;
	_String += CStrNonTracked::CFormat("        File: {}" DMibNewLine) << _pFile;
	_String += CStrNonTracked::CFormat("        Line: {}" DMibNewLine) << _Line;
}

#ifdef DMibContract_AnyEnabled

namespace NMib::NContract
{
	NStr::CStrNonTracked fg_GetLastContractMessageLockHeld();
}

constinit NMib::NThread::CLowLevelLockAggregate g_LastContractLock = {DAggregateInit};
int32 g_LastContractLine = 0;
ch8 g_LastContractFile[1024] = {0};
ch8 g_LastContractType[1024] = {0};
ch8 g_LastContractStatement[1024] = {0};
ch8 g_LastContractDetailed[1024] = {0};
bool g_bLastContractValid = false;

inline_never bool fg_FailContract(ch8 const *_pFile, int32 _Line, ch8 const *_pContractType, ch8 const *_pStatement, NMib::NStr::CStrNonTracked const *_pDetailed)
{
	NMib::NStr::CStrNonTracked Message;
	if (_pStatement)
		Message = NMib::NStr::CStrNonTracked::CFormat("Contract violation: {} ({})") << _pContractType << _pStatement;
	else
		Message = NMib::NStr::CStrNonTracked::CFormat("Contract violation: {}") << _pContractType;

	NMib::NStr::CStrNonTracked LastContractMessage;
	{
		DMibLock(g_LastContractLock);
		g_LastContractLine = _Line;
		if (_pFile)
			NMib::NStr::fg_StrCopy(g_LastContractFile, _pFile, 1024);
		else
			g_LastContractFile[0] = 0;
		if (_pContractType)
			NMib::NStr::fg_StrCopy(g_LastContractType, _pContractType, 1024);
		else
			g_LastContractType[0] = 0;
		if (_pStatement)
			NMib::NStr::fg_StrCopy(g_LastContractStatement, _pStatement, 1024);
		else
			g_LastContractStatement[0] = 0;

		if (_pDetailed)
			NMib::NStr::fg_StrCopy(g_LastContractDetailed, _pDetailed->f_GetStr(), 1024);
		else
			g_LastContractDetailed[0] = 0;
		g_bLastContractValid = true;
		LastContractMessage = NMib::NContract::fg_GetLastContractMessageLockHeld();
		g_bLastContractValid = false;
	}

	switch (NMib::NSys::fg_Debug_ReportContractFailure(_pFile, _Line, NMib::NMisc::fg_FunctionPtrToVoidPtr(&fg_FailContract), Message))
	{
	case NMib::EDebugCheckFailureAction_NotHandled:
	case NMib::EDebugCheckFailureAction_Break:
		{
			if (_pStatement)
				DMibTrace(DMibPFileLineFormat " Contract violation: {} ({})" DMibNewLine, _pFile, _Line, _pContractType, _pStatement);
			else
				DMibTrace(DMibPFileLineFormat " Contract violation: {}" DMibNewLine, _pFile, _Line, _pContractType);
			NMib::NSys::fg_System_ReportContractViolation(LastContractMessage);
			{
				DMibLock(g_LastContractLock);
				g_bLastContractValid = true;
			}
			return true;
		}
		break;
	case NMib::EDebugCheckFailureAction_Abort:
		{
			NMib::NSys::fg_System_ExitProcess(211);
		}
		break;
	case NMib::EDebugCheckFailureAction_Continue:
		{
		}
		break;
	}

	return false;
}
#endif

namespace NMib::NContract
{
#ifdef DMibContract_AnyEnabled
	CContractBreak g_ContractBreak = {};

	NStr::CStrNonTracked fg_GetLastContractMessage()
	{
		DMibLock(g_LastContractLock);
		return fg_GetLastContractMessageLockHeld();
	}

	NStr::CStrNonTracked fg_GetLastContractMessageLockHeld()
	{
		if (g_bLastContractValid)
		{
			if (*g_LastContractStatement)
			{
				return NStr::CStrNonTracked::CFormat("{}({}): Contract violation: {} ({})" DMibNewLine "{}")
					<< g_LastContractFile
					<< g_LastContractLine
					<< g_LastContractType
					<< g_LastContractStatement
					<< g_LastContractDetailed
				;
			}
			else
			{
				return NStr::CStrNonTracked::CFormat("{}({}): Contract violation: {}" DMibNewLine "{}")
					<< g_LastContractFile
					<< g_LastContractLine
					<< g_LastContractType
					<< g_LastContractDetailed
				;
			}
		}
		return NStr::CStrNonTracked();
	}
#endif

	namespace NPrivate
	{
		constinit NStorage::TCAggregate<NThread::TCThreadLocal<TCAutoClearInt<bool, true>>, 64> g_Enabled = {DAggregateInit};
		bool g_bGlobalEnabled = true;

		void fg_EnableContractsInThisThread(bool _bEnabled)
		{
			*(*g_Enabled) = _bEnabled;
		}

		bool fg_ContractsEnabledInThisThread()
		{
			if (!g_bGlobalEnabled)
				return false;

			if (g_Enabled.f_WasDestructed())
				return true;

			return *(*g_Enabled);
		}
	}

	CContractViolation::CContractViolation
		(
			DMibStaticStorage ch8 const *_pType
			, DMibStaticStorage ch8 const *_pFile
			, int32 _Line
			, DMibStaticStorage ch8 const *_pFunction
			, DMibKeepsArgument ch8 const *_pVariables
			, DMibStaticStorage ch8 const *_pStatement
			, bool _bCallstack
			, DMibStaticStorage ch8 const *_pClassName
		)
		: mp_pType(_pType)
		, mp_pFile(_pFile)
		, mp_Line(_Line)
		, mp_pFunction(_pFunction)
		, mp_pVariables(_pVariables)
		, mp_pStatement(_pStatement)
		, mp_pClassName(_pClassName)
	{
	}

	NStr::CStrNonTracked CContractViolation::f_ComposeLogMessage() const
	{
		NStr::CStrNonTracked Return;
		fg_LogViolation(Return, mp_pType, mp_pFile, mp_Line, mp_pFunction, mp_pVariables, mp_pStatement, false, mp_pClassName);

		Return += NStr::CStrNonTracked::CFormat("Bug Id:{\n}    {}{\n}") << f_BugId();

		return Return;
	}

	uint32 CContractViolation::f_BugId() const
	{
		return (NMib::NStr::CStrNonTracked(mp_pStatement) + NMib::NStr::CStrNonTracked(mp_pFunction)).f_Hash();
	}

	DMibStaticStorage ch8 const *CContractViolation::f_GetType() const
	{
		return mp_pType;
	}

	DMibStaticStorage ch8 const *CContractViolation::f_GetFile() const
	{
		return mp_pFile;
	}

	int32 CContractViolation::f_GetLine() const
	{
		return mp_Line;
	}

	DMibStaticStorage ch8 const *CContractViolation::f_GetFunction() const
	{
		return mp_pFunction;
	}

	ch8 const *CContractViolation::f_GetVariables() const
	{
		return mp_pVariables;
	}

	DMibStaticStorage ch8 const *CContractViolation::f_GetStatement() const
	{
		return mp_pStatement;
	}

	DMibStaticStorage ch8 const *CContractViolation::f_GetClassName() const
	{
		return mp_pClassName;
	}

	namespace
	{
		struct CContractLoggerThreadLocal
		{
			CContractLoggerThreadLocal() = default;
			CContractLoggerThreadLocal(CContractLoggerThreadLocal const &_Other);

			mutable NThread::CMutual m_Lock;
			NFunction::TCFunction<void (CContractViolation const &_ContractViolation)> m_fOnContractViolation;
		};

		CContractLoggerThreadLocal::CContractLoggerThreadLocal(CContractLoggerThreadLocal const &_Other)
		{
			DMibLock(_Other.m_Lock);
			m_fOnContractViolation = _Other.m_fOnContractViolation;
		}

		constinit NStorage::TCAggregate<NMib::NThread::TCThreadLocal<CContractLoggerThreadLocal, NMib::NMemory::CAllocator_Heap, NMib::NThread::EThreadLocalFlag_Inherit>> g_ContratLogger =
			{
				DAggregateInit
			}
		;
	}

	auto fg_SetContractLogger(NFunction::TCFunction<void (CContractViolation const &_ContractViolation)> const &_fContractLogger)
		-> NFunction::TCFunction<void (CContractViolation const &_ContractViolation)>
	{
		auto &TreadLocal = **g_ContratLogger;
		auto fOldLogger = TreadLocal.m_fOnContractViolation;

		DMibLock(TreadLocal.m_Lock);
		TreadLocal.m_fOnContractViolation = _fContractLogger;
		return fOldLogger;
	}

#if defined DMibContract_AnyEnabled
	NFunction::TCFunction<void (CContractViolation const &_ContractViolation)> fg_SetContractLoggerThrowExceptions()
	{
		using namespace NMib::NStr;
		return fg_SetContractLogger
			(
				[](CContractViolation const &_ContractViolation)
				{
					using namespace NMib::NStr;
					CStrNonTracked Message;
					if (*_ContractViolation.f_GetClassName())
					{
						if (*_ContractViolation.f_GetVariables())
						{
							Message
								= CStrNonTracked::CFormat("{} in {} where:{}")
								<< _ContractViolation.f_GetStatement()
								<< _ContractViolation.f_GetClassName()
								<< _ContractViolation.f_GetVariables()
							;
						}
						else
							Message = CStrNonTracked::CFormat("{} in {}") << _ContractViolation.f_GetStatement() << _ContractViolation.f_GetClassName();
					}
					else
					{
						if (*_ContractViolation.f_GetVariables())
							Message = CStrNonTracked::CFormat("{} where:{}") << _ContractViolation.f_GetStatement() << _ContractViolation.f_GetVariables();
						else
							Message = CStrNonTracked::CFormat("{}") << _ContractViolation.f_GetStatement();
					}
					if (fg_StrCmp(_ContractViolation.f_GetType(), "Require") == 0)
					{
						throw CContractException_Require
							(
								"CContractException_Require"
								, _ContractViolation.f_GetFile()
								, _ContractViolation.f_GetLine()
								, _ContractViolation.f_GetFunction()
								, Message
								, true
							)
						;
					}
					else if (fg_StrCmp(_ContractViolation.f_GetType(), "Ensure") == 0)
					{
						throw CContractException_Ensure
							(
								"CContractException_Ensure"
								, _ContractViolation.f_GetFile()
								, _ContractViolation.f_GetLine()
								, _ContractViolation.f_GetFunction()
								, Message
								, true
							)
						;
					}
					else if (fg_StrCmp(_ContractViolation.f_GetType(), "Check") == 0)
					{
						throw CContractException_Check
							(
								"CContractException_Check"
								, _ContractViolation.f_GetFile()
								, _ContractViolation.f_GetLine()
								, _ContractViolation.f_GetFunction()
								, Message
								, true
							)
						;
					}
					else if (fg_StrCmp(_ContractViolation.f_GetType(), "NeverGetHere") == 0)
					{
						throw CContractException_NeverGetHere
							(
								"CContractException_NeverGetHere"
								, _ContractViolation.f_GetFile()
								, _ContractViolation.f_GetLine()
								, _ContractViolation.f_GetFunction()
								, Message
								, true
							)
						;
					}
					else
						throw CContractException("CContractException", _ContractViolation.f_GetFile(), _ContractViolation.f_GetLine(), _ContractViolation.f_GetFunction(), Message, true);
				}
			)
		;
	}
#endif

	CContractBreakpointEnablerScope::CContractBreakpointEnablerScope()
		: mp_fOldLogger(fg_SetContractLogger(NFunction::TCFunction<void (CContractViolation const &_ContractViolation)>(&CContractBreakpointEnablerScope::fsp_DoDebugBreak)))
	{
	}

	CContractBreakpointEnablerScope::~CContractBreakpointEnablerScope()
	{
		fg_SetContractLogger(mp_fOldLogger);
	}

	void CContractBreakpointEnablerScope::fsp_DoDebugBreak(CContractViolation const &_ContractViolation)
	{
		DMibPDebugBreak;
	}

	namespace NPrivate
	{
#ifdef DMibContractConfigure_RequireEnabled
		auto fg_HandleRequireViolation
			(
				DMibStaticStorage ch8 const *_pFile
				, int32 _Line
				, DMibStaticStorage ch8 const *_pFunction
				, ch8 const *_pVariables
				, DMibStaticStorage ch8 const *_pStatement
				, bool _bCallstack
			)
			-> bool
		{
			if (!g_ContratLogger.f_WasDestructed() && !!(**g_ContratLogger).m_fOnContractViolation)
			{
				(**g_ContratLogger).m_fOnContractViolation(CContractViolation("Require", _pFile, _Line, _pFunction, _pVariables, _pStatement, false, ""));
				return false;
			}
			NStr::CStrNonTracked String = DMibNewLine;
			fg_LogViolation(String, "Require", _pFile, _Line, _pFunction, _pVariables, _pStatement, _bCallstack);
			DMibTrace("{}" DMibNewLine, String);
			return fg_FailContract(_pFile, _Line, "DMibRequire", _pStatement, &String);
		}
#endif
#ifdef DMibContractConfigure_EnsureEnabled
		auto fg_HandleEnsureViolation
			(
				DMibStaticStorage ch8 const *_pFile
				, int32 _Line
				, DMibStaticStorage ch8 const *_pFunction
				, ch8 const *_pVariables
				, DMibStaticStorage ch8 const *_pStatement
				, bool _bCallstack
			)
			-> bool
		{
			if (!g_ContratLogger.f_WasDestructed() && !!(**g_ContratLogger).m_fOnContractViolation)
			{
				(**g_ContratLogger).m_fOnContractViolation(CContractViolation("Ensure", _pFile, _Line, _pFunction, _pVariables, _pStatement, false, ""));
				return false;
			}
			NStr::CStrNonTracked String = DMibNewLine;
			fg_LogViolation(String, "Ensure", _pFile, _Line, _pFunction, _pVariables, _pStatement, _bCallstack);
			DMibTrace("{}" DMibNewLine, String);
			return fg_FailContract(_pFile, _Line, "DMibEnsure", _pStatement, &String);
		}
#endif
#ifdef DMibContractConfigure_CheckEnabled
		auto fg_HandleCheckViolation
			(
				DMibStaticStorage ch8 const *_pFile
				, int32 _Line
				, DMibStaticStorage ch8 const *_pFunction
				, ch8 const *_pVariables
				, DMibStaticStorage ch8 const *_pStatement
				, bool _bCallstack
			)
			-> bool
		{
			if (!g_ContratLogger.f_WasDestructed() && !!(**g_ContratLogger).m_fOnContractViolation)
			{
				(**g_ContratLogger).m_fOnContractViolation(CContractViolation("Check", _pFile, _Line, _pFunction, _pVariables, _pStatement, false, ""));
				return false;
			}
			NStr::CStrNonTracked String = DMibNewLine;
			fg_LogViolation(String, "Check", _pFile, _Line, _pFunction, _pVariables, _pStatement, _bCallstack);
			DMibTrace("{}" DMibNewLine, String);
			return fg_FailContract(_pFile, _Line, "DMibCheck", _pStatement, &String);
		}
#endif
#ifdef DMibContractConfigure_NeverGetHereEnabled
		bool fg_HandleNeverGetHereViolation(DMibStaticStorage ch8 const *_pFile, int32 _Line, DMibStaticStorage ch8 const *_pFunction, ch8 const *_pVariables, bool _bCallstack)
		{
			if (!g_ContratLogger.f_WasDestructed() && !!(**g_ContratLogger).m_fOnContractViolation)
			{
				(**g_ContratLogger).m_fOnContractViolation(CContractViolation("NeverGetHere", _pFile, _Line, _pFunction, _pVariables, "", false, ""));
				return false;
			}
			NStr::CStrNonTracked String = DMibNewLine;
			fg_LogViolation(String, "NeverGetHere", _pFile, _Line, _pFunction, _pVariables, 0, _bCallstack);
			DMibTrace("{}" DMibNewLine, String);
			return fg_FailContract(_pFile, _Line, "DMibNeverGetHere", 0, &String);
		}
#endif

#if defined DMibContract_AnyEnabled
		CContractBase::CContractBase(DMibStaticStorage ch8 const *_pFile, int32 _Line, DMibStaticStorage ch8 const *_pFunction, DMibStaticStorage ch8 const *_pStatement)
			: mp_pFile(_pFile)
			, mp_Line(_Line)
			, mp_pFunction(_pFunction)
			, mp_pStatement(_pStatement)
			, mp_Variables()
		{
		}

		CContractBase::operator bool () const
		{
			return false;
		}
#endif

#ifdef DMibContractConfigure_RequireEnabled
		CContractRequire::CContractRequire(DMibStaticStorage ch8 const *_pFile, int32 _Line, DMibStaticStorage ch8 const *_pFunction, DMibStaticStorage ch8 const *_pStatement)
			: CContractBase(_pFile, _Line, _pFunction, _pStatement)
		{
		}

		bool CContractRequire::operator = (bool _bVariablesLogged) const
		{
			if (fg_HandleRequireViolation(mp_pFile, mp_Line, mp_pFunction, mp_Variables.f_GetStr(), mp_pStatement, DMibContractConfigure_Callstack))
				return true;
			return false;
		}
#endif

#ifdef DMibContractConfigure_EnsureEnabled
		CContractEnsure::CContractEnsure(DMibStaticStorage ch8 const *_pFile, int32 _Line, DMibStaticStorage ch8 const *_pFunction, DMibStaticStorage ch8 const *_pStatement)
			: CContractBase(_pFile, _Line, _pFunction, _pStatement)
		{
		}

		bool CContractEnsure::operator = (bool _bVariablesLogged) const
		{
			if (fg_HandleEnsureViolation(mp_pFile, mp_Line, mp_pFunction, mp_Variables.f_GetStr(), mp_pStatement, DMibContractConfigure_Callstack))
				return true;
			return false;
		}
#endif

#ifdef DMibContractConfigure_CheckEnabled
		CContractCheck::CContractCheck(DMibStaticStorage ch8 const *_pFile, int32 _Line, DMibStaticStorage ch8 const *_pFunction, DMibStaticStorage ch8 const *_pStatement)
			: CContractBase(_pFile, _Line, _pFunction, _pStatement)
		{
		}

		bool CContractCheck::operator = (bool _bVariablesLogged) const
		{
			if (fg_HandleCheckViolation(mp_pFile, mp_Line, mp_pFunction, mp_Variables.f_GetStr(), mp_pStatement, DMibContractConfigure_Callstack))
				return true;
			return false;
		}
#endif

#ifdef DMibContractConfigure_NeverGetHereEnabled
		CContractNeverGetHere::CContractNeverGetHere(DMibStaticStorage ch8 const *_pFile, int32 _Line, DMibStaticStorage ch8 const *_pFunction)
			: CContractBase(_pFile, _Line, _pFunction, nullptr)
		{
		}

		bool CContractNeverGetHere::operator = (bool _bVariablesLogged) const
		{
			if (fg_HandleNeverGetHereViolation(mp_pFile, mp_Line, mp_pFunction, mp_Variables.f_GetStr(), DMibContractConfigure_Callstack))
				return true;
			return false;
		}
#endif

		CDisableReturnValue::CDisableReturnValue()
		{
		}

		CDisableReturnValue::~CDisableReturnValue()
		{
		}

		CDisableReturnValue::operator bool () const
		{
			return false;
		}
	}

#if defined DMibContract_AnyEnabled
	CEnableContracts::CEnableContracts(bool _bEnable)
		: mp_bOldEnabled(NPrivate::fg_ContractsEnabledInThisThread())
	{
		NPrivate::fg_EnableContractsInThisThread(_bEnable);
	}

	CEnableContracts::~CEnableContracts()
	{
		NPrivate::fg_EnableContractsInThisThread(mp_bOldEnabled);
	}
#else
	CEnableContracts::CEnableContracts(bool _bEnable)
		: mp_bOldEnabled(false)
	{
	}

	CEnableContracts::~CEnableContracts()
	{
	}
#endif
}
