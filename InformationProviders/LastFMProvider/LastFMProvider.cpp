//	/*
// 	*
// 	* Copyright (C) 2003-2010 Alexandros Economou
//	*
//	* This file is part of Jaangle (http://www.jaangle.com)
// 	*
// 	* This Program is free software; you can redistribute it and/or modify
// 	* it under the terms of the GNU General Public License as published by
// 	* the Free Software Foundation; either version 2, or (at your option)
// 	* any later version.
// 	*
// 	* This Program is distributed in the hope that it will be useful,
// 	* but WITHOUT ANY WARRANTY; without even the implied warranty of
// 	* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// 	* GNU General Public License for more details.
// 	*
// 	* You should have received a copy of the GNU General Public License
// 	* along with GNU Make; see the file COPYING. If not, write to
// 	* the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.
// 	* http://www.gnu.org/copyleft/gpl.html
// 	*
//	*/ 

#include "stdafx.h"
#include "LastFMProvider.h"
#include <memory>
#include "cStringUtils.h"
#include "stlStringUtils.h"
#include "WebPageUtilities.h"
#include "XmlLiteUtilities.h"
#include <xmllite.h>
#pragma comment( lib, "xmllite.lib" )

#ifdef _USRDLL
std::vector<IInfoProvider*>	s_createdIPs;
extern "C" __declspec(dllexport) UINT GetInfoProviderCount()
{
	return 1;
}
extern "C" __declspec(dllexport) IInfoProvider* CreateInfoProvider(UINT idx)
{
	if (idx == 0)
	{
		IInfoProvider* pIP = new LastFMProvider;
		s_createdIPs.push_back(pIP);
		return pIP;
	}
	return NULL;
}
extern "C" __declspec(dllexport) BOOL DeleteInfoProvider(IInfoProvider* pIP)
{
	std::vector<IInfoProvider*>::iterator it = s_createdIPs.begin();
	for (; it != s_createdIPs.end(); it++)
	{
		if (*it == pIP)
		{
			delete pIP;
			s_createdIPs.erase(it);
			return TRUE;
		}
	}
	return FALSE;
}
#endif


static BOOL ReadWikiXmlText(const std::string& xml, LPCTSTR elementName, std::wstring& value)
{
 CComPtr<IStream> stream; CComPtr<IXmlReader> reader;
 if (FAILED(ReadOnlyMemStream::Create((LPBYTE)xml.c_str(), (ULONG)xml.size(), FALSE, &stream))) return FALSE;
 if (FAILED(CreateXmlReader(__uuidof(IXmlReader), (void**)&reader, NULL))) return FALSE;
 if (FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit))) return FALSE;
 if (FAILED(reader->SetInput(stream))) return FALSE;
 XmlNodeType type; const WCHAR* name = NULL;
 while (reader->Read(&type) == S_OK)
 {
  if (type == XmlNodeType_Element && reader->GetLocalName(&name, NULL) == S_OK && _tcscmp(name, elementName) == 0)
  {
   while (reader->Read(&type) == S_OK)
   {
    if (type == XmlNodeType_Text || type == XmlNodeType_CDATA)
    {
     const WCHAR* text = NULL;
     if (reader->GetValue(&text, NULL) == S_OK && text != NULL) { value = text; return !value.empty(); }
    }
    if (type == XmlNodeType_EndElement) break;
   }
   return FALSE;
  }
 }
 return FALSE;
}

static BOOL ReadWikiThumbnailUrl(const std::string& xml, std::wstring& value)
{
 CComPtr<IStream> stream; CComPtr<IXmlReader> reader;
 if (FAILED(ReadOnlyMemStream::Create((LPBYTE)xml.c_str(), (ULONG)xml.size(), FALSE, &stream))) return FALSE;
 if (FAILED(CreateXmlReader(__uuidof(IXmlReader), (void**)&reader, NULL))) return FALSE;
 if (FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit))) return FALSE;
 if (FAILED(reader->SetInput(stream))) return FALSE;
 XmlNodeType type; const WCHAR* name = NULL;
 while (reader->Read(&type) == S_OK)
 {
  if (type == XmlNodeType_Element && reader->GetLocalName(&name, NULL) == S_OK && _tcscmp(name, _T("thumbnail")) == 0)
  {
   if (reader->MoveToAttributeByName(_T("source"), NULL) == S_OK)
   {
    const WCHAR* url = NULL;
    if (reader->GetValue(&url, NULL) == S_OK && url != NULL) { value = url; return !value.empty(); }
   }
  }
 }
 return FALSE;
}

LPCTSTR cLastFMServers[] =
{
	_T("English"),
	_T("Deutsch"),
	_T("Español"),
	_T("Français"),
	_T("Italiano"),
	_T("Polski"),
	_T("Português"),
	_T("Svenska"),
	_T("Türkçe"),
	_T("Руccкий"),
	_T("日本語"),
	_T("简体中文"),
	NULL
};

LPCTSTR cLastFMServersURL[] = 
{
	_T("www.last.fm"),
	_T("www.lastfm.de"),
	_T("www.lastfm.es"),
	_T("www.lastfm.fr"),
	_T("www.lastfm.it"),
	_T("www.lastfm.pl"),
	_T("www.lastfm.com.br"),
	_T("www.lastfm.se"),
	_T("www.lastfm.com.tr"),
	_T("www.lastfm.ru"),
	_T("www.lastfm.jp"),
	_T("cn.last.fm"),
	NULL
};

LPCTSTR cLastFMProviderSettings[] = 
{
	_T("Language"),
	NULL
};


#ifdef _UNITTESTING
const int lastSizeOf = 668;

BOOL LastFMProvider::UnitTest()
{
	if (lastSizeOf != sizeof(LastFMProvider))
		TRACE(_T("TestLastFMProvider. Object Size Changed. Was: %d - Is: %d\r\n"), lastSizeOf, sizeof(LastFMProvider));

	LastFMProvider g;
	HINTERNET hNet = InternetOpen(_T("UnitTest"), INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, NULL);
	g.SetInternetHandle(hNet);
	//Successful
	Request req(IInfoProvider::SRV_ArtistBio);
	req.artist = _T("Afghan whigs");
	Result res;
	UNITTEST(g.OpenRequest(req));
	while (g.GetNextResult(res))
	{
		MessageBox(0, 
			res.main, 
			res.additionalInfo, 
			0);
	}

	req.service = IInfoProvider::SRV_ArtistImage;
	UNITTEST(g.OpenRequest(req));
	LPCTSTR tmpFile = _T("c:\\test.jpg");
	while (g.GetNextResult(res))
	{
		if (MoveFile(res.main, tmpFile))
			ShellExecute(0, _T("open"), tmpFile, 0,0,0);
		int ret = MessageBox(0, _T("more pictures?"), _T("???"), MB_YESNO);
		VERIFY(DeleteFile(tmpFile));
		if (ret != IDYES)
			break;
	}

	//=== Check the fallback

	req.artist = _T("Ρόδες");
	req.service = IInfoProvider::SRV_ArtistBio;
	g.m_lastFMServer = 7;
	UNITTEST(g.OpenRequest(req));
	while (g.GetNextResult(res))
	{
		MessageBox(0, 
			res.main, 
			res.additionalInfo, 
			0);
	}
	g.m_lastFMServer = 0;


	//Misstagged
	req.service = IInfoProvider::SRV_ArtistBio;
	req.artist = _T("Ana Belen");
	UNITTEST(g.OpenRequest(req));
	while (g.GetNextResult(res))
	{
		MessageBox(0, 
			res.main, 
			res.additionalInfo, 
			0);
	}

	req.service = IInfoProvider::SRV_ArtistImage;
	UNITTEST(g.OpenRequest(req));
	while (g.GetNextResult(res))
	{
		if (MoveFile(res.main, tmpFile))
			ShellExecute(0, _T("open"), tmpFile, 0,0,0);
		int ret = MessageBox(0, _T("more pictures?"), _T("???"), MB_YESNO);
		VERIFY(DeleteFile(tmpFile));
		if (ret != IDYES)
			break;
	}

	//Bad
	req.service = IInfoProvider::SRV_ArtistBio;
	req.artist = _T("Γιάννης Αγγελάκας & οι επισκέπτες");
	UNITTEST(g.OpenRequest(req));
	while (g.GetNextResult(res))
	{
		MessageBox(0, 
			res.main, 
			res.additionalInfo, 
			0);
	}

	req.service = IInfoProvider::SRV_ArtistImage;
	UNITTEST(g.OpenRequest(req));
	while (g.GetNextResult(res))
	{
		if (MoveFile(res.main, tmpFile))
			ShellExecute(0, _T("open"), tmpFile, 0,0,0);
		int ret = MessageBox(0, _T("more pictures?"), _T("???"), MB_YESNO);
		VERIFY(DeleteFile(tmpFile));
		if (ret != IDYES)
			break;
	}


	g.SetInternetHandle(0);
	InternetCloseHandle(hNet);
	return TRUE;
}
#endif

//It may use info in various languages
static INT LastFMProviderInstances = 0;

LastFMProvider::LastFMProvider():
m_hNet(NULL),
m_lastFMServer(0),
m_curResult(-1),
m_request(SRV_First)
{
	//I ve change it because .tmp files were left in the app dir (when closing the application while downloading)
	TCHAR tmpPath[MAX_PATH];
	GetTempPath(MAX_PATH, tmpPath);
	_sntprintf(m_TempFile, MAX_PATH, _T("%slfm%d.tmp"), tmpPath, LastFMProviderInstances);
	LastFMProviderInstances++;
}

IInfoProvider* LastFMProvider::Clone() const
{
	IInfoProvider* pIP = new LastFMProvider;
	pIP->SetInternetHandle(GetInternetHandle());
	IConfigurableHelper::TransferConfiguration(*this, *pIP);
	return pIP;
}

LastFMProvider::~LastFMProvider()
{
	DeleteFile(m_TempFile);//Delete the file if it exists
}

BOOL LastFMProvider::CanHandle(ServiceEnum service) const
{
	switch (service)
	{
	case IInfoProvider::SRV_ArtistBio:
	case IInfoProvider::SRV_ArtistImage:
		return TRUE;
	}
	return FALSE;
}

BOOL LastFMProvider::OpenRequest(const Request& request)
{
	ASSERT(request.IsValid());
	if (!request.IsValid())
		return FALSE;

	switch (request.service)
	{
	case SRV_ArtistBio:
	case SRV_ArtistImage:
		m_artist = request.artist;
		m_request.artist = m_artist.c_str();
		break;
	default:
		return FALSE;
	}

	m_request.service = request.service;
	m_curResult = 0;
	return TRUE;
}

BOOL LastFMProvider::GetNextResult(Result& result)
{
	m_result.clear();
	result.service = m_request.service;
	switch (m_request.service)
	{
	case SRV_ArtistBio:
		GetArtistBio();
		break;
	case SRV_ArtistImage:
		GetArtistPicture();
		break;
	}
	if (m_result.empty())
		return FALSE;
	result.additionalInfo = _T("Wikipedia / Wikimedia Commons");
	result.main = m_result.c_str();
	return TRUE;
}

BOOL LastFMProvider::GetLastFMServer(std::basic_string<TCHAR>& server, INT lastFMServer)
{
	ASSERT(m_lastFMServer >= 0 && m_lastFMServer < sizeof(cLastFMServersURL)/sizeof(LPCTSTR));
	if (m_lastFMServer >= 0 && m_lastFMServer < sizeof(cLastFMServersURL)/sizeof(LPCTSTR))
	{
		server = _T("http://");
		server += cLastFMServersURL[lastFMServer];
		return TRUE;
	}
	return FALSE;
}

//void LastFMProvider::FixURLParameter(std::tstring& str)
//{
//	//DWORD bfLen = 1000;
//	//TCHAR bf[1000];
//	//InternetCanonicalizeUrl(str.c_str(), bf, &bfLen, NULL);
//	//str = bf;
//
//	replace(str, _T("\""), _T("%22"));
//	replace(str, _T("&"), _T("%26"));
//	replace(str, _T(" "), _T("+"));
//}


BOOL LastFMProvider::IsWikiPageValid(LPCTSTR wikiPage)
{
	if (_tcsstr(wikiPage, _T("/+wiki/edit\">")) != NULL)
	{
		TRACE(_T("@2 LastFMProvider::IsWikiPageValid. Wiki requests addition."));
		return FALSE;
	}
	return TRUE;
}



BOOL LastFMProvider::GetArtistBio()
{
 if (m_curResult > 0) return FALSE;
 m_curResult++;
 std::tstring encodedArtist;
 URLEncode(encodedArtist, m_artist.c_str());
 std::tstring url = _T("https://en.wikipedia.org/w/api.php?action=query&prop=extracts&exintro=1&explaintext=1&redirects=1&titles=");
 url += encodedArtist; url += _T("&format=xml");
 std::string page;
 if (!DownloadWebPage(page, m_hNet, url.c_str())) return FALSE;
 std::wstring biography;
 if (!ReadWikiXmlText(page, _T("extract"), biography)) return FALSE;
 m_result = biography;
 return TRUE;
}


BOOL LastFMProvider::GetArtistPicture()
{
 if (m_curResult > 0) return FALSE;
 m_curResult++;
 std::tstring encodedArtist;
 URLEncode(encodedArtist, m_artist.c_str());
 std::tstring url = _T("https://en.wikipedia.org/w/api.php?action=query&prop=pageimages&piprop=thumbnail&pithumbsize=600&redirects=1&titles=");
 url += encodedArtist; url += _T("&format=xml");
 std::string page;
 if (!DownloadWebPage(page, m_hNet, url.c_str())) return FALSE;
 std::wstring imageUrl;
 if (!ReadWikiThumbnailUrl(page, imageUrl)) return FALSE;
 if (!DownloadToFile(m_TempFile, m_hNet, imageUrl.c_str())) return FALSE;
 HANDLE file = CreateFile(m_TempFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
 if (file == INVALID_HANDLE_VALUE) return FALSE;
 DWORD size = GetFileSize(file, NULL); CloseHandle(file);
 if (size < 2000) { DeleteFile(m_TempFile); return FALSE; }
 m_result = m_TempFile;
 return TRUE;
}


LPCTSTR LastFMProvider::GetModuleInfo(ModuleInfo mi) const
{
	switch (mi)
	{
	case IPI_UniqueID:		return _T("LAFM");
	case IPI_Name:			return _T("Wikipedia / Wikimedia Commons");
	case IPI_Author:		return _T("Alex Economou");
	case IPI_VersionStr:	return _T("2");
	case IPI_VersionNum:	return _T("2");
	case IPI_Description:	return _T("Retrieves artist biographies and thumbnail images from Wikipedia");
	case IPI_HomePage:		return _T("http://teenspirit.artificialspirit.com");
	case IPI_Email:			return _T("alex@artificialspirit.com");
	}
	return NULL;
}


//LPTSTR LastFMProvider::RetrieveBiography(LPSTR Page)
//{
//	ASSERT(Page != NULL);
//	if (strstr(Page, "Nothing has been written here yet.") != NULL)
//		return NULL;//Filter out empty pages
//	char* start = strstr(Page, "/forum/markup#artistwikitags");
//	if (start == NULL)	return NULL;
//	start = strstr(start++, "<div class=\"f\">");
//	if (start == NULL)	return NULL;
//	start = strstr(++start, "</div>");
//	if (start == NULL)	return NULL;
//	start = strstr(++start, "</div>");
//	if (start == NULL)	return NULL;
//	start = strstr(++start, "</div>");
//	if (start == NULL)	return NULL;
//	start += 6;
//	char* end = strstr(++start, "<div");
//	if (end == NULL)	return NULL;
//	return RetrieveHtmlText(start, end);
//}



BOOL LastFMProvider::GetURL(LPCSTR start, LPSTR bf, UINT bfLen)
{
	LPCSTR posEnd = strchr(start, '"');
	if (posEnd == NULL || posEnd - start >= (INT)bfLen)
		return FALSE;
	strncpy(bf, start, posEnd - start);
	bf[posEnd - start] = 0; 
	return TRUE;
}

BOOL LastFMProvider::GetSettingInfo(INT settingIndex, IConfigurable::SettingInfo& setting) const
{
 return FALSE;
}
INT LastFMProvider::GetIntSetting(INT settingIndex) const				
{
	switch (settingIndex)
	{
	case 0:
		return m_lastFMServer;
	}
	ASSERT(0);
	return 0;
}

void LastFMProvider::SetIntSetting(INT settingIndex, INT intVal)			
{
	switch (settingIndex)
	{
	case 0:
		if (intVal >= 0 && intVal < sizeof(cLastFMServers) / sizeof(LPCTSTR))
			m_lastFMServer = intVal;
		break;
	default:
		ASSERT(0);
	}
}
