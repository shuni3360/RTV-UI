static int AnnotationTier(const std::string &annotation, const std::string &label)
{
	for (size_t pos = annotation.find(label); pos != std::string::npos; pos = annotation.find(label, pos + 1))
	{
		if (pos > 0 && std::isalnum(static_cast<unsigned char>(annotation[pos - 1])))
		{
			continue;
		}
		size_t start = pos + label.size();
		while (start < annotation.size() && (annotation[start] == ' ' || annotation[start] == ':'))
		{
			start++;
		}
		size_t end = start;
		while (end < annotation.size() && std::isdigit(static_cast<unsigned char>(annotation[end])))
		{
			end++;
		}
		int tier = end > start && end - start <= 2 ? std::atoi(annotation.substr(start, end - start).c_str()) : 0;
		if (tier >= 1 && tier <= 10)
		{
			return tier;
		}
	}
	return 0;
}

void RTV_ReadTierAnnotation(MapEntry &e)
{
	std::string annotation = str::ToLower(e.displayName.substr(e.mapName.size()));
	int both = AnnotationTier(annotation, "t");
	int classic = AnnotationTier(annotation, "ckz");
	int vanilla = AnnotationTier(annotation, "vnl");
	if (classic || both)
	{
		e.classicTiers = {classic ? classic : both};
	}
	if (vanilla || both)
	{
		e.vanillaTiers = {vanilla ? vanilla : both};
	}
}

std::string RTV_BareMapName(const MapEntry &e)
{
	if (e.toraTagged) return e.mapName;
	const std::string &name = e.Name();
	return name.substr(0, name.find(" ("));
}

bool MapLister::ParseLine(const std::string &rawLine, MapEntry &out)
{
	mmu::MapListEntry parsed;
	if (!mmu::ParseMapListLine(rawLine, parsed))
	{
		return false;
	}

	out.displayName = parsed.displayName;
	out.mapName = parsed.mapName;
	out.workshopId = parsed.workshopId;
	out.isWorkshop = parsed.isWorkshop;

	if (!tora::parse(out)) return false;
    if (!out.toraTagged) RTV_ReadTierAnnotation(out);
	return true;
}

static void MakeNameUnique(MapEntry &e)
{
	e.mapName += " (" + e.workshopId + ")";
}

bool MapLister::ReadFile(const char *path, std::vector<MapEntry> &out)
{
	FILE *fp = fopen(path, "r");
	if (!fp)
	{
		return false;
	}

	std::unordered_set<std::string> listed;
	std::unordered_set<std::string> ids;
	std::unordered_map<std::string, bool> mapNames; // whether a workshop map has it
	char line[512];
	while (fgets(line, sizeof(line), fp))
	{
		MapEntry entry;
		if (!ParseLine(std::string(line), entry))
		{
			continue;
		}
		// Workshop maps can have any display name, so "Grotto Beginner" and "Grotto Pro" both read as map "Grotto".
		const auto sameName = mapNames.find(str::ToLower(entry.mapName));
		const bool clash = sameName != mapNames.end();
		if ((!entry.toraTagged && listed.count(str::ToLower(RTV_BareMapName(entry)))) || (entry.isWorkshop && ids.count(entry.workshopId))
			|| (clash && !(entry.isWorkshop && sameName->second)))
		{
			MMU_LOG_WARN("maplist.txt lists '%s' more than once, keeping the first entry.\n", entry.displayName.c_str());
			continue;
		}
		listed.insert(str::ToLower(RTV_BareMapName(entry)));
		ids.insert(entry.workshopId);
		mapNames.emplace(str::ToLower(entry.mapName), entry.isWorkshop);
		if (clash)
		{
			MakeNameUnique(entry);
		}
		out.push_back(std::move(entry));
	}

	fclose(fp);
	return true;
}

