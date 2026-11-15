#ifndef _ZQUICKSAVE_H_
#define _ZQUICKSAVE_H_

#include <string>
#include <vector>
#include <string.h>

using namespace std;

class ZSaveWriter
{
public:
	vector<char> buf;

	void PutBytes(const void *data, int size)
	{
		if(size <= 0) return;
		const char *c = (const char*)data;
		buf.insert(buf.end(), c, c + size);
	}
	void PutInt(int v) { PutBytes(&v, sizeof(int)); }
	void PutDouble(double v) { PutBytes(&v, sizeof(double)); }
	void PutChar(unsigned char v) { PutBytes(&v, 1); }
	void PutBool(bool v) { PutChar(v ? 1 : 0); }
	void PutString(const string &s) { PutInt((int)s.size()); PutBytes(s.data(), (int)s.size()); }
	void PutBlob(const vector<char> &b) { PutInt((int)b.size()); if(b.size()) PutBytes(&b[0], (int)b.size()); }
};

class ZSaveReader
{
public:
	ZSaveReader(const char *data_, int size_) { data = data_; size = size_; pos = 0; ok = true; }

	const char *data;
	int size;
	int pos;
	bool ok;

	bool GetBytes(void *out, int n)
	{
		if(n < 0 || pos + n > size) { ok = false; memset(out, 0, n > 0 ? n : 0); return false; }
		memcpy(out, data + pos, n);
		pos += n;
		return true;
	}
	int GetInt() { int v = 0; GetBytes(&v, sizeof(int)); return v; }
	double GetDouble() { double v = 0; GetBytes(&v, sizeof(double)); return v; }
	unsigned char GetChar() { unsigned char v = 0; GetBytes(&v, 1); return v; }
	bool GetBool() { return GetChar() != 0; }
	bool CountOk(int n, int item_size) { if(n < 0 || (long long)n * item_size > size - pos) { ok = false; return false; } return true; }
	string GetString()
	{
		int n = GetInt();
		if(!CountOk(n, 1)) return string();
		string s(data + pos, n);
		pos += n;
		return s;
	}
	ZSaveReader GetBlob()
	{
		int n = GetInt();
		if(!CountOk(n, 1)) return ZSaveReader(data, 0);
		ZSaveReader sub(data + pos, n);
		pos += n;
		return sub;
	}
};

#endif
