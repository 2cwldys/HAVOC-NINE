/*
h9_handsbake.cpp -- H9: the generated hands baked on a worker thread, without the engine

Nothing of the bake is done on the thread that draws the game. A Baker owns one worker thread (started on the first request,
gone after four idle seconds, started again when it is wanted) and these jobs, run in this order: a player model's analysis
(its files read and its surface built: once for the model, shared by every bake of it, the last four kept, a kept one used
again unless its file changed size), a view model's look (which of its textures are the arms and the kicking body), and a bake
of a view model's picture for the player model. Jobs wait in three queues (priority 0, 1, 2), and a job for a player model
that is no longer the current one is dropped when it comes up or called off while it runs (h9hg::Cancel, which the rules look
at). The worker reads the files itself through the C runtime from the game's folders; one that lies in an archive is asked for
(PopFileWanted) and the main thread reads it through the engine once and hands it over (ProvideFile). The worker makes no
engine call and no GL call. The main thread's side of it is a mutex taken for a moment: asking, and taking a finished picture.

THE FILES. The baked picture of a view model is kept in the player model's own folder (models/player/<model>/, wherever the
.mdl was read from), and read from there when it is there and made again when it is not:
    <model>_h9hands_<view model>_<w>x<h>_<length>-<model crc>-<view crc>.bmp     (the arms)
    <model>_h9legs_<view model>_<w>x<h>_<length>-<model crc>-<view crc>.bmp      (v_melee's kicking body)
<length> is the player .mdl's size, <model crc> a CRC-32 of it, its T.mdl when it has one, and the rules' version, <view crc> one
of the view model's file. After one is written the older files of that model, view model and kind are deleted, and the
pictures of the model that an earlier version kept (<model>_h9hands256x256_...).
*/

#include "h9_handsbake.h"
#include "h9_handsgen.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdio.h>
#include <string.h>
#include <thread>

#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif

namespace h9hg
{
namespace
{
const int kKeptPlayers = 4;
const int kIdleSeconds = 4;

long DiskSize(const std::string& path)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return -1;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fclose(f);
	return len;
}

bool ReadDisk(const std::string& path, std::vector<unsigned char>& out)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (f == nullptr)
		return false;
	fseek(f, 0, SEEK_END);
	const long len = ftell(f);
	fseek(f, 0, SEEK_SET);
	bool ok = len > 0;
	if (ok)
	{
		out.resize(len);
		ok = fread(out.data(), 1, len, f) == (size_t)len;
	}
	fclose(f);
	return ok;
}

bool WriteDisk(const std::string& path, const std::vector<unsigned char>& data)
{
	const std::string part = path + ".part";
	FILE* f = fopen(part.c_str(), "wb");
	if (f == nullptr)
		return false;
	const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
	if (fclose(f) != 0 || !ok)
	{
		remove(part.c_str());
		return false;
	}
	remove(path.c_str());
	if (rename(part.c_str(), path.c_str()) != 0)
	{
		remove(part.c_str());
		return false;
	}
	return true;
}

std::vector<std::string> FilesIn(const std::string& folder)
{
	std::vector<std::string> names;
#ifdef _WIN32
	struct _finddata_t fd;
	const intptr_t h = _findfirst((folder + "/*").c_str(), &fd);
	if (h != -1)
	{
		do
			if ((fd.attrib & _A_SUBDIR) == 0)
				names.push_back(fd.name);
		while (_findnext(h, &fd) == 0);
		_findclose(h);
	}
#else
	DIR* d = opendir(folder.c_str());
	if (d != nullptr)
	{
		for (struct dirent* e; (e = readdir(d)) != nullptr;)
			names.push_back(e->d_name);
		closedir(d);
	}
#endif
	return names;
}

struct SurfaceFree
{
	void operator()(PlayerSurface* s) const { FreePlayerSurface(s); }
};

// a player model, analysed
struct PlayerData
{
	std::string name;
	std::string key;    // <length>-<model crc>
	std::string folder; // the folder on disk the .mdl is in, "" none
	long length;
	std::unique_ptr<PlayerSurface, SurfaceFree> surface; // NULL: it is no biped
};

// a view model, looked at
struct ViewData
{
	std::string base; // its file's name without the folder and the extension
	unsigned int crc;
	bool has[2];
	Picture pic[2];
};

enum JobType
{
	kPlayerJob,
	kViewJob,
	kBakeJob
};

struct Job
{
	JobType type;
	unsigned gen;
	std::string player, view;
	int kind;
	int priority;
	std::string waitPath;
};

enum Fetch
{
	kFound,
	kMissing,
	kWait
};
} // namespace

struct Baker::Impl
{
	std::mutex m;
	std::condition_variable cv;
	std::thread worker;
	bool running, stop, usable, busy;
	std::vector<std::string> roots;
	std::string filesFolder;
	std::atomic<unsigned> gen;
	std::string currentPlayer;
	std::deque<Job> queue[3];
	std::vector<Job> waiting;
	std::deque<BakeResult> results;
	std::map<std::string, ViewInfo> infos;
	std::set<std::string> viewAsked, pending;
	std::deque<std::string> wanted;
	std::set<std::string> wantedAsked;
	std::map<std::string, std::vector<unsigned char>> provided;

	// the worker's own (nothing else touches them)
	std::list<std::shared_ptr<PlayerData>> players;
	std::map<std::string, std::shared_ptr<ViewData>> views;

	Impl() : running(false), stop(false), usable(true), busy(false), gen(1) {}

	// ---- the main thread's side, under the lock ---------------------------------------------------------------------------
	void EnsureThread()
	{
		if (running || !usable || stop)
			return;
#ifdef __EMSCRIPTEN__
		// the browser build has neither a worker thread nor exceptions: nothing is baked there
		usable = false;
#else
		try
		{
			if (worker.joinable())
				worker.join();
			worker = std::thread(&Impl::Loop, this);
			running = true;
		}
		catch (...)
		{
			usable = false;
		}
#endif
	}

	bool HasJob() const
	{
		return !queue[0].empty() || !queue[1].empty() || !queue[2].empty();
	}

	static std::string Key(const std::string& view, int kind, unsigned g)
	{
		return view + "|" + (kind == kArms ? "a" : "b") + "|" + std::to_string(g);
	}

	// a job set aside until the file it waits for comes (or goes back on its queue when it already has)
	void Park(const Job& job, const std::string& path)
	{
		std::lock_guard<std::mutex> l(m);
		if (provided.find(path) != provided.end())
		{
			queue[job.priority].push_front(job);
			cv.notify_one();
			return;
		}
		if (wantedAsked.insert(path).second)
			wanted.push_back(path);
		Job j = job;
		j.waitPath = path;
		waiting.push_back(j);
	}

	void PushResult(const Job& job, BakeResult& r)
	{
		std::lock_guard<std::mutex> l(m);
		pending.erase(Key(job.view, job.kind, job.gen));
		if (job.gen == gen.load())
			results.push_back(std::move(r));
	}

	void Forget(const Job& job)
	{
		std::lock_guard<std::mutex> l(m);
		pending.erase(Key(job.view, job.kind, job.gen));
	}

	// ---- the worker ---------------------------------------------------------------------------------------------------
	bool PopJob(Job& job)
	{
		for (int q = 0; q < 3; q++)
			while (!queue[q].empty())
			{
				job = queue[q].front();
				queue[q].pop_front();
				if (job.type != kViewJob && job.gen != gen.load())
				{
					pending.erase(Key(job.view, job.kind, job.gen));
					continue;
				}
				return true;
			}
		return false;
	}

	void Loop()
	{
		for (;;)
		{
			Job job;
			{
				std::unique_lock<std::mutex> l(m);
				for (;;)
				{
					if (stop)
					{
						running = false;
						return;
					}
					if (PopJob(job))
						break;
					if (!cv.wait_for(l, std::chrono::seconds(kIdleSeconds), [this] { return stop || HasJob(); }) && !HasJob())
					{
						running = false;
						return;
					}
				}
				busy = true;
			}
			Run(job);
			{
				std::lock_guard<std::mutex> l(m);
				busy = false;
			}
		}
	}

	// A file by its path under the game's folders: from the folders, or what the main thread handed over. `root` is the folder it
	// was read from ("" from the hand-over).
	Fetch Read(const std::string& rel, std::vector<unsigned char>& out, std::string& root, bool diskOnly)
	{
		std::vector<std::string> folders;
		{
			std::lock_guard<std::mutex> l(m);
			folders = roots;
			if (!diskOnly)
			{
				const auto it = provided.find(rel);
				if (it != provided.end())
				{
					if (it->second.empty())
						return kMissing;
					out = it->second;
					root.clear();
					return kFound;
				}
			}
		}
		for (const std::string& r : folders)
			if (ReadDisk(r + "/" + rel, out))
			{
				root = r;
				return kFound;
			}
		return diskOnly ? kMissing : kWait;
	}

	void Run(const Job& job)
	{
		if (job.type == kViewJob)
			RunView(job, job.view);
		else if (job.type == kPlayerJob)
			GetPlayer(job, job.player);
		else
			RunBake(job);
	}

	// ---- a player model --------------------------------------------------------------------------------------------------
	// The analysed model: kept, or read and built now. NULL with `parked` when its file is waited for; NULL with `called` when
	// the work was called off; a PlayerData without a surface when the file is not there or the model is no biped.
	std::shared_ptr<PlayerData> GetPlayer(const Job& job, const std::string& name, bool* parked = nullptr, bool* called = nullptr)
	{
		for (auto it = players.begin(); it != players.end(); ++it)
			if ((*it)->name == name)
			{
				std::shared_ptr<PlayerData> d = *it;
				const long now = d->folder.empty() ? d->length : DiskSize(d->folder + "/" + name + ".mdl");
				if (now == d->length)
				{
					players.erase(it);
					players.push_front(d);
					return d;
				}
				players.erase(it); // its file changed: read again
				break;
			}

		const std::string rel = "models/player/" + name + "/" + name;
		std::vector<unsigned char> mdl, tmdl;
		std::string root, troot;
		Fetch f = Read(rel + ".mdl", mdl, root, false);
		if (f == kWait)
		{
			Park(job, rel + ".mdl");
			if (parked != nullptr)
				*parked = true;
			return nullptr;
		}
		std::shared_ptr<PlayerData> d(new PlayerData());
		d->name = name;
		d->length = (long)mdl.size();
		if (f == kFound)
		{
			// its T.mdl, when it has one: beside the .mdl on disk, or from the hand-over when the .mdl came so
			const bool onDisk = !root.empty();
			const Fetch t = Read(rel + "T.mdl", tmdl, troot, onDisk);
			if (t == kWait)
			{
				Park(job, rel + "T.mdl");
				if (parked != nullptr)
					*parked = true;
				return nullptr;
			}
			if (t != kFound)
				tmdl.clear();
			unsigned int crc = Crc32(0, mdl.data(), mdl.size());
			if (!tmdl.empty())
				crc = Crc32(crc, tmdl.data(), tmdl.size());
			const unsigned int version = kVersion;
			crc = Crc32(crc, &version, sizeof(version));
			char key[48];
			snprintf(key, sizeof(key), "%ld-%08x", d->length, crc);
			d->key = key;
			if (onDisk)
				d->folder = root + "/models/player/" + name;
			const Model model{mdl.data(), (int)mdl.size(), tmdl.empty() ? nullptr : tmdl.data(), (int)tmdl.size()};
			const Cancel cancel{&gen, job.gen};
			d->surface.reset(PlayerSurfaceOf(model, &cancel));
			if (!d->surface && cancel.Is())
			{
				if (called != nullptr)
					*called = true;
				return nullptr;
			}
		}
		players.push_front(d);
		while ((int)players.size() > kKeptPlayers)
			players.pop_back();
		return d;
	}

	// ---- a view model ---------------------------------------------------------------------------------------------------------
	// Looks at the view model once; false when its file is waited for
	bool RunView(const Job& job, const std::string& path)
	{
		if (views.find(path) != views.end())
			return true;
		std::vector<unsigned char> data, tdata;
		std::string root;
		const Fetch f = Read(path, data, root, false);
		if (f == kWait)
		{
			Park(job, path);
			return false;
		}
		std::shared_ptr<ViewData> v(new ViewData());
		ViewInfo info;
		memset(&info, 0, sizeof(info));
		v->has[0] = v->has[1] = false;
		v->crc = 0;
		if (f == kFound)
		{
			// a model whose textures lie in <name>T.mdl
			int numtextures = -1;
			if (data.size() >= 184)
				memcpy(&numtextures, data.data() + 180, 4);
			if (numtextures == 0 && path.size() > 4)
			{
				std::string troot;
				const std::string tpath = path.substr(0, path.size() - 4) + "T.mdl";
				const Fetch t = Read(tpath, tdata, troot, !root.empty());
				if (t == kWait)
				{
					Park(job, tpath);
					return false;
				}
				if (t != kFound)
					tdata.clear();
			}
			v->crc = Crc32(0, data.data(), data.size());
			if (!tdata.empty())
				v->crc = Crc32(v->crc, tdata.data(), tdata.size());
			const Model m{data.data(), (int)data.size(), tdata.empty() ? nullptr : tdata.data(), (int)tdata.size()};
			for (int k = 0; k < 2; k++)
				if (ViewPicture(m, k, v->pic[k]))
				{
					v->has[k] = true;
					info.has[k] = true;
					info.slot[k] = v->pic[k].slot;
					info.width[k] = v->pic[k].width;
					info.height[k] = v->pic[k].height;
					info.flags[k] = v->pic[k].flags;
				}
		}
		size_t cut = path.find_last_of("/\\");
		v->base = path.substr(cut == std::string::npos ? 0 : cut + 1);
		if (v->base.size() > 4)
			v->base.resize(v->base.size() - 4);
		views[path] = v;
		std::lock_guard<std::mutex> l(m);
		infos[path] = info;
		return true;
	}

	// ---- a bake ---------------------------------------------------------------------------------------------------------------
	void RunBake(const Job& job)
	{
		bool parked = false, called = false;
		std::shared_ptr<PlayerData> pd = GetPlayer(job, job.player, &parked, &called);
		if (parked || called)
		{
			if (called)
				Forget(job);
			return;
		}
		BakeResult r;
		r.player = job.player;
		r.view = job.view;
		r.kind = job.kind;
		r.ok = false;
		r.width = r.height = 0;
		if (!pd || !pd->surface)
		{
			PushResult(job, r);
			return;
		}
		if (!RunView(job, job.view))
			return;
		const std::shared_ptr<ViewData> vd = views[job.view];
		if (!vd->has[job.kind])
		{
			PushResult(job, r);
			return;
		}
		const Picture& pic = vd->pic[job.kind];

		std::string folder, filesFolder_;
		{
			std::lock_guard<std::mutex> l(m);
			filesFolder_ = filesFolder;
		}
		folder = filesFolder_.empty() ? pd->folder : filesFolder_;
		char head[320], name[400];
		snprintf(head, sizeof(head), "%s_h9%s_%s_%dx%d_", pd->name.c_str(), job.kind == kArms ? "hands" : "legs", vd->base.c_str(), pic.width,
			pic.height);
		snprintf(name, sizeof(name), "%s%s-%08x.bmp", head, pd->key.c_str(), vd->crc);

		Bake bake;
		std::vector<unsigned char> bytes;
		bool ok = !folder.empty() && ReadDisk(folder + "/" + name, bytes) && DecodeBmp(bytes.data(), bytes.size(), pic.width, pic.height, bake);
		if (!ok)
		{
			std::vector<unsigned char> data, tdata;
			std::string root;
			Fetch f = Read(job.view, data, root, false);
			if (f == kWait)
			{
				Park(job, job.view);
				return;
			}
			if (f == kFound)
			{
				int numtextures = -1;
				if (data.size() >= 184)
					memcpy(&numtextures, data.data() + 180, 4);
				if (numtextures == 0 && job.view.size() > 4)
				{
					std::string troot;
					if (Read(job.view.substr(0, job.view.size() - 4) + "T.mdl", tdata, troot, !root.empty()) != kFound)
						tdata.clear();
				}
				const Model m{data.data(), (int)data.size(), tdata.empty() ? nullptr : tdata.data(), (int)tdata.size()};
				const Cancel cancel{&gen, job.gen};
				ok = BakeView(*pd->surface, m, job.kind, bake, &cancel);
				if (!ok && cancel.Is())
				{
					Forget(job);
					return;
				}
				if (ok && !folder.empty())
				{
					EncodeBmp(bake, bytes);
					if (WriteDisk(folder + "/" + name, bytes))
						DeleteOlder(folder, pd->name, job.kind, head, name);
				}
			}
		}
		if (ok)
		{
			r.ok = true;
			r.width = pic.width;
			r.height = pic.height;
			r.rgba.resize((size_t)pic.width * pic.height * 4);
			ToRgba(pic, bake, r.rgba.data());
		}
		PushResult(job, r);
	}

	// the files of this model, view model and kind that are not this one, and the recoloured pictures an earlier version kept for
	// the model (<model>_h9hands256x256_..., a size right after the kind)
	static void DeleteOlder(const std::string& folder, const std::string& player, int kind, const std::string& head, const std::string& mine)
	{
		const std::string older = player + (kind == kArms ? "_h9hands" : "_h9legs");
		for (const std::string& n : FilesIn(folder))
		{
			if (n.size() <= 4 || n.compare(n.size() - 4, 4, ".bmp") != 0 || n == mine)
				continue;
			const bool same = n.size() > head.size() + 4 && n.compare(0, head.size(), head) == 0;
			const bool legacy = n.size() > older.size() && n.compare(0, older.size(), older) == 0 && n[older.size()] >= '0' && n[older.size()] <= '9';
			if (same || legacy)
				remove((folder + "/" + n).c_str());
		}
	}
};

// ---- the interface ----------------------------------------------------------------------------------------------------------------

Baker::Baker() : p(new Impl()) {}

Baker::~Baker()
{
	{
		std::lock_guard<std::mutex> l(p->m);
		p->stop = true;
	}
	p->cv.notify_all();
	if (p->worker.joinable())
		p->worker.join();
	delete p;
}

void Baker::SetRoots(const std::vector<std::string>& roots)
{
	std::lock_guard<std::mutex> l(p->m);
	p->roots = roots;
}

void Baker::SetFilesFolder(const std::string& folder)
{
	std::lock_guard<std::mutex> l(p->m);
	p->filesFolder = folder;
}

void Baker::ChangePlayer(const std::string& name)
{
	std::lock_guard<std::mutex> l(p->m);
	p->gen.fetch_add(1);
	p->currentPlayer = name;
	for (int q = 0; q < 3; q++)
	{
		std::deque<Job> keep;
		for (const Job& j : p->queue[q])
			if (j.type == kViewJob)
				keep.push_back(j);
		p->queue[q].swap(keep);
	}
	std::vector<Job> keep;
	for (const Job& j : p->waiting)
		if (j.type == kViewJob)
			keep.push_back(j);
	p->waiting.swap(keep);
	p->results.clear();
	p->pending.clear();

	Job job;
	job.type = kPlayerJob;
	job.gen = p->gen.load();
	job.player = name;
	job.kind = 0;
	job.priority = 0;
	p->queue[0].push_front(job);
	p->EnsureThread();
	p->cv.notify_one();
}

void Baker::WantView(const std::string& path)
{
	std::lock_guard<std::mutex> l(p->m);
	if (p->infos.find(path) != p->infos.end() || !p->viewAsked.insert(path).second)
		return;
	Job job;
	job.type = kViewJob;
	job.gen = 0;
	job.view = path;
	job.kind = 0;
	job.priority = 0;
	p->queue[0].push_front(job);
	p->EnsureThread();
	p->cv.notify_one();
}

bool Baker::GetView(const std::string& path, ViewInfo& out)
{
	std::lock_guard<std::mutex> l(p->m);
	const auto it = p->infos.find(path);
	if (it == p->infos.end())
		return false;
	out = it->second;
	return true;
}

void Baker::Request(const std::string& path, int kind, int priority)
{
	std::lock_guard<std::mutex> l(p->m);
	if (p->currentPlayer.empty() || kind < 0 || kind > 1)
		return;
	priority = std::min(std::max(priority, 0), 2);
	const std::string key = Impl::Key(path, kind, p->gen.load());
	if (!p->pending.insert(key).second)
	{
		// one that waits behind others is wanted sooner now
		for (int q = priority + 1; q < 3; q++)
			for (auto it = p->queue[q].begin(); it != p->queue[q].end(); ++it)
				if (it->type == kBakeJob && it->kind == kind && it->view == path && it->gen == p->gen.load())
				{
					Job sooner = *it;
					p->queue[q].erase(it);
					sooner.priority = priority;
					p->queue[priority].push_back(sooner);
					return;
				}
		return;
	}
	Job job;
	job.type = kBakeJob;
	job.gen = p->gen.load();
	job.player = p->currentPlayer;
	job.view = path;
	job.kind = kind;
	job.priority = priority;
	p->queue[priority].push_back(job);
	p->EnsureThread();
	p->cv.notify_one();
}

bool Baker::PopResult(BakeResult& out)
{
	std::lock_guard<std::mutex> l(p->m);
	if (p->results.empty())
		return false;
	out = std::move(p->results.front());
	p->results.pop_front();
	return true;
}

bool Baker::PopFileWanted(std::string& path)
{
	std::lock_guard<std::mutex> l(p->m);
	if (p->wanted.empty())
		return false;
	path = p->wanted.front();
	p->wanted.pop_front();
	return true;
}

void Baker::ProvideFile(const std::string& path, const unsigned char* data, size_t length)
{
	std::lock_guard<std::mutex> l(p->m);
	p->provided[path] = std::vector<unsigned char>(data, data + (data != nullptr ? length : 0));
	std::vector<Job> still;
	for (const Job& j : p->waiting)
	{
		if (j.waitPath == path)
			p->queue[std::min(std::max(j.priority, 0), 2)].push_front(j);
		else
			still.push_back(j);
	}
	p->waiting.swap(still);
	p->EnsureThread();
	p->cv.notify_one();
}

bool Baker::Idle()
{
	std::lock_guard<std::mutex> l(p->m);
	return !p->HasJob() && p->waiting.empty() && !p->busy;
}

bool Baker::Usable() const
{
	std::lock_guard<std::mutex> l(p->m);
	return p->usable;
}
} // namespace h9hg
