/*
 * Copyright (C) 2018-2026 Werner Turing <werner.turing@protonmail.com>
 *
 * This file is part of multi-delogo.
 *
 * multi-delogo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * multi-delogo is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with multi-delogo.  If not, see <http://www.gnu.org/licenses/>.
 */
#include <utility>
#include <stdexcept>
#include <vector>
#include <algorithm>

#include <glibmm/object.h>

#include "filter-generator/Filters.hpp"
#include "filter-generator/FilterList.hpp"

#include "common/Exceptions.hpp"

#include "FilterListModel.hpp"


using namespace mdl;


FilterEntry::FilterEntry(int start_frame, fg::filter_ptr filter)
  : Glib::ObjectBase("FilterEntry")
  , filter_(filter)
  , property_start_frame_(*this, "start_frame", start_frame)
  , property_filter_name_(*this, "filter_name", filter->name())
{
}


int FilterEntry::start_frame() const
{
  return property_start_frame().get_value();
}


fg::filter_ptr FilterEntry::filter() const
{
  return filter_;
}


std::string FilterEntry::filter_name() const
{
  return property_filter_name().get_value();
}


Glib::PropertyProxy_ReadOnly<int> FilterEntry::property_start_frame() const
{
  return property_start_frame_.get_proxy();
}


Glib::PropertyProxy_ReadOnly<Glib::ustring> FilterEntry::property_filter_name()  const
{
  return property_filter_name_.get_proxy();
}


FilterListModel::FilterListModel(fg::FilterList& filter_list)
  : Glib::ObjectBase(typeid(FilterListModel))
  , Gio::ListModel()
  , filter_list_(filter_list)
{
}


FilterListModel::~FilterListModel()
{
}


Glib::RefPtr<FilterListModel> FilterListModel::create(fg::FilterList& filter_list)
{
  return Glib::make_refptr_for_instance<FilterListModel>(new FilterListModel(filter_list));
}


Glib::RefPtr<const FilterEntry> FilterListModel::get_by_start_frame(int start_frame) const
{
  auto filter = filter_list_.get_by_start_frame(start_frame);
  if (!filter) {
    return nullptr;
  }

  return Glib::make_refptr_for_instance<FilterEntry>(new FilterEntry(filter->first, filter->second));
}


Glib::RefPtr<const FilterEntry> FilterListModel::get_for_frame(int frame) const
{
  auto filter = filter_list_.get_filter_for_frame(frame);
  if (!filter) {
    return nullptr;
  }

  return Glib::make_refptr_for_instance<FilterEntry>(new FilterEntry(filter->first, filter->second));
}


gint FilterListModel::get_start_frame_of_next_filter(int current_frame) const
{
  auto current_filter_iter = filter_list_.iter_for_frame(current_frame);
  auto next_filter_iter = current_filter_iter == filter_list_.end()
    ? filter_list_.begin()
    : ++current_filter_iter;
  if (next_filter_iter == filter_list_.end()) {
    return -1;
  }

  return next_filter_iter->first;
}


gint FilterListModel::get_position(int start_frame) const
{
  return filter_list_.get_position(start_frame);
}


void FilterListModel::insert(int start_frame, fg::filter_ptr filter)
{
  if (filter_list_.get_by_start_frame(start_frame)) {
    throw DuplicateRowException();
  }

  filter_list_.insert(start_frame, filter);
  gint position = filter_list_.get_position(start_frame);
  items_changed(position, 0, 1);
}


void FilterListModel::remove(int start_frame)
{
  gint position = filter_list_.get_position(start_frame);
  if (position == -1) {
    return;
  }

  filter_list_.remove(start_frame);
  items_changed(position, 1, 0);
}


void FilterListModel::change_filter(int start_frame, fg::filter_ptr filter)
{
  gint position = filter_list_.get_position(start_frame);
  if (position == -1) {
    return;
  }

  filter_list_.insert(start_frame, filter);
  items_changed(position, 1, 1);
}


void FilterListModel::change_start_frame(int old_start_frame, int new_start_frame)
{
  int old_size = filter_list_.size();

  if (change_start_frame_without_notification(old_start_frame, new_start_frame)) {
    // Causing the whole list to be read again is inefficient, but an
    // attempt to notify the removal of the old item and inclusion
    // (or replacement) of the new position caused a segfault deep
    // inside Gtk.
    items_changed(0, old_size, filter_list_.size());
  }
}


bool FilterListModel::change_start_frame_without_notification(int old_start_frame, int new_start_frame)
{
  gint old_position = filter_list_.get_position(old_start_frame);
  if (old_position == -1) {
    return false;
  }

  filter_list_.change_start_frame(old_start_frame, new_start_frame);
  return true;
}


std::pair<int, int> FilterListModel::shift_frames(int start, int end, int amount)
{
  auto start_iter = filter_list_.iter_for_frame(start);
  if (start_iter == filter_list_.end()) {
    start_iter = filter_list_.begin();
  }
  if (start_iter != filter_list_.end() && start_iter->first < start) {
    ++start_iter;
  }

  auto end_iter = filter_list_.iter_for_frame(end);
  if (end_iter == filter_list_.end()) {
    return std::make_pair(0, 0);
  }

  int actual_start_frame = start_iter->first;
  int actual_end_frame = end_iter->first;
  if (actual_start_frame > actual_end_frame) {
    return std::make_pair(0, 0);
  }

  int old_size = filter_list_.size();

  std::vector<int> start_frames;
  for (auto i = start_iter; i != std::next(end_iter); ++i) {
    start_frames.push_back(i->first);
  }

  if (amount > 0) {
    std::reverse(start_frames.begin(), start_frames.end());
  }

  for (auto i = start_frames.begin(); i != start_frames.end(); ++i) {
    int original_start_frame = *i;
    change_start_frame_without_notification(original_start_frame, original_start_frame + amount);
  }

  // Could be improved to only notify the range that was changed
  items_changed(0, old_size, filter_list_.size());

  return std::make_pair(actual_start_frame, actual_end_frame);
}


GType FilterListModel::get_item_type_vfunc()
{
  return FilterEntry::get_type();
}


guint FilterListModel::get_n_items_vfunc()
{
  return filter_list_.size();
}


gpointer FilterListModel::get_item_vfunc(guint position)
{
  auto maybe_filter = filter_list_.get_by_position(position);
  if (!maybe_filter) {
    return nullptr;
  }

  auto entry = new FilterEntry(maybe_filter->first, maybe_filter->second);
  return entry->gobj();
}
