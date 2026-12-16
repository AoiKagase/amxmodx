#pragma once

#include <memory>
#include <string>
#include <vector>

// Each pooled SQL task owns its cells. Reuse ordinary results, but release
// the high-water allocation on the worker when the next result is small.
class SqlResultTable
{
	using Cells = std::vector<std::unique_ptr<std::string>>;
	Cells cells_;

public:
	void prepare(size_t count)
	{
		if (cells_.size() > 4096 && count < cells_.size() / 4)
			Cells().swap(cells_);
		if (count > cells_.size())
			cells_.resize(count);
	}

	size_t allocated() const { return cells_.size(); }

	const std::string *operator[](size_t index) const
	{
		return index < cells_.size() ? cells_[index].get() : nullptr;
	}

	void set(size_t index, const char *value)
	{
		// Some drivers only know the final row count after iteration.
		if (index >= cells_.size())
			cells_.resize(index + 1);
		auto &cell = cells_[index];
		if (!value)
			cell.reset();
		else if (cell)
			*cell = value;
		else
			cell.reset(new std::string(value));
	}
};
