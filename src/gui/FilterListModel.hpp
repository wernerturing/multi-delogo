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
#ifndef MDL_FILTER_LIST_MODEL_H
#define MDL_FILTER_LIST_MODEL_H

#include <utility>
#include <exception>

#include <glibmm/object.h>
#include <glibmm/property.h>
#include <giomm/listmodel.h>

#include "filter-generator/Filters.hpp"
#include "filter-generator/FilterList.hpp"


namespace mdl {
  class FilterEntry : public Glib::Object
  {
  protected:
    FilterEntry(int start_frame, fg::filter_ptr filter);

  public:
    int start_frame() const;
    fg::filter_ptr filter() const;
    std::string filter_name() const;

    Glib::PropertyProxy_ReadOnly<int> property_start_frame() const;
    Glib::PropertyProxy_ReadOnly<Glib::ustring> property_filter_name() const;

  private:
    fg::filter_ptr filter_;

    Glib::Property<int> property_start_frame_;
    Glib::Property<Glib::ustring> property_filter_name_;

    friend class FilterListModel;
  };


  class FilterListModel : public Gio::ListModel, public Glib::Object
  {
  protected:
    FilterListModel(fg::FilterList& filter_list);
    virtual ~FilterListModel();

  public:
    static Glib::RefPtr<FilterListModel> create(fg::FilterList& filter_list);

    Glib::RefPtr<const FilterEntry> get_by_start_frame(int start_frame) const;
    Glib::RefPtr<const FilterEntry> get_for_frame(int frame) const;
    gint get_start_frame_of_next_filter(int current_frame) const;
    gint get_position(int start_frame) const;

    void insert(int start_frame, fg::filter_ptr filter);
    void remove(int start_frame);
    void change_filter(int start_frame, fg::filter_ptr filter);
    void change_start_frame(int old_start_frame, int new_start_frame);

    std::pair<int, int> shift_frames(int start, int end, int amount);

  protected:
    GType get_item_type_vfunc() override;
    guint get_n_items_vfunc() override;
    gpointer get_item_vfunc(guint position) override;

  private:
    fg::FilterList& filter_list_;

    bool change_start_frame_without_notification(int old_start_frame, int new_start_frame);
  };
}

#endif // MDL_FILTER_LIST_MODEL_H
