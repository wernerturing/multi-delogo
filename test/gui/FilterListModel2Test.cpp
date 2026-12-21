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
#include <memory>
#include <vector>

#include <gtkmm.h>

#include "filter-generator/Filters.hpp"
#include "filter-generator/FilterList.hpp"

#include "common/Exceptions.hpp"

#include "FilterListModel2.hpp"


#define BOOST_TEST_MODULE filterlist model
#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

#include "../TestHelpers.hpp"


class GtkInitialization
{
public:
  GtkInitialization()
  {
    Glib::init();
  }
};
BOOST_GLOBAL_FIXTURE(GtkInitialization);


#define MAX_SAVED_CALLS 10
class FilterModelFixture
{
public:
  FilterModelFixture()
  {
    list.insert(1, fg::filter_ptr(new fg::DelogoFilter(0, 0, 0, 0)));
    list.insert(201, fg::filter_ptr(new fg::DrawboxFilter(2, 2, 2, 2)));
    list.insert(101, fg::filter_ptr(new fg::NullFilter()));

    model = mdl::FilterListModel2::create(list);

    model->signal_items_changed().connect(sigc::mem_fun(*this, &FilterModelFixture::items_changed_callback));
  }

  void items_changed_callback(guint position, guint removed, guint added)
  {
    received_position[items_changed_calls] = position;
    received_removed[items_changed_calls] = removed;
    received_added[items_changed_calls] = added;
    ++items_changed_calls;
  }

  fg::FilterList list;
  Glib::RefPtr<mdl::FilterListModel2> model;

  guint items_changed_calls = 0;
  guint received_position[MAX_SAVED_CALLS];
  guint received_removed[MAX_SAVED_CALLS];
  guint received_added[MAX_SAVED_CALLS];
};
BOOST_FIXTURE_TEST_SUITE(filterlist_model, FilterModelFixture)


BOOST_AUTO_TEST_CASE(test_get_item_type)
{
  BOOST_CHECK_EQUAL(model->get_item_type(), mdl::FilterEntry::get_type());
}


BOOST_AUTO_TEST_CASE(test_get_n_items)
{
  BOOST_CHECK_EQUAL(model->get_n_items(), 3);
}


BOOST_AUTO_TEST_CASE(test_get_typed_object_existing)
{
  auto entry = model->get_typed_object<mdl::FilterEntry>(1);
  BOOST_REQUIRE(entry);
  BOOST_CHECK_EQUAL(entry->start_frame(), 101);
  BOOST_CHECK_EQUAL(entry->filter()->type(), fg::FilterType::NO_OP);
  BOOST_CHECK_EQUAL(entry->filter()->name(), "none");
}


BOOST_AUTO_TEST_CASE(test_get_typed_object_non_existing)
{
  auto entry = model->get_typed_object<mdl::FilterEntry>(3);
  BOOST_CHECK(entry == nullptr);
}


BOOST_AUTO_TEST_CASE(test_get_by_start_frame)
{
  auto entry = model->get_by_start_frame(101);
  BOOST_CHECK_EQUAL(entry->filter()->type(), fg::FilterType::NO_OP);
}


BOOST_AUTO_TEST_CASE(test_get_by_start_frame_non_existing)
{
  auto entry = model->get_by_start_frame(105);
  BOOST_CHECK(!entry);
}


BOOST_AUTO_TEST_CASE(test_get_by_start_frame_in_empty_model)
{
  fg::FilterList empty_list;
  Glib::RefPtr<mdl::FilterListModel2> empty_model = mdl::FilterListModel2::create(empty_list);

  auto entry = empty_model->get_by_start_frame(10);
  BOOST_CHECK(!entry);
}


BOOST_AUTO_TEST_CASE(test_get_for_frame)
{
  auto filter = model->get_for_frame(150);
  BOOST_CHECK_EQUAL(filter->start_frame(), 101);
  BOOST_CHECK_EQUAL(filter->filter()->type(), fg::FilterType::NO_OP);
}


BOOST_AUTO_TEST_CASE(test_get_for_frame_in_empty_model)
{
  fg::FilterList empty_list;
  Glib::RefPtr<mdl::FilterListModel2> empty_model = mdl::FilterListModel2::create(empty_list);

  auto filter = empty_model->get_for_frame(10);
  BOOST_CHECK(!filter);
}


BOOST_AUTO_TEST_CASE(test_get_for_frame_without_filter)
{
  fg::FilterList filters;
  filters.insert(101, fg::filter_ptr(new fg::DelogoFilter(10, 10, 100, 100)));
  Glib::RefPtr<mdl::FilterListModel2> model = mdl::FilterListModel2::create(filters);

  auto filter = model->get_for_frame(50);
  BOOST_CHECK(!filter);
}


BOOST_AUTO_TEST_CASE(test_get_start_frame_of_next_filter)
{
  gint frame = model->get_start_frame_of_next_filter(150);
  BOOST_CHECK_EQUAL(frame, 201);
}


BOOST_AUTO_TEST_CASE(test_get_start_frame_of_next_filter_before_first_filter)
{
  fg::FilterList filters;
  filters.insert(101, fg::filter_ptr(new fg::DelogoFilter(10, 10, 100, 100)));
  Glib::RefPtr<mdl::FilterListModel2> model = mdl::FilterListModel2::create(filters);
  gint frame = model->get_start_frame_of_next_filter(15);
  BOOST_CHECK_EQUAL(frame, 101);
}


BOOST_AUTO_TEST_CASE(test_get_start_frame_of_next_filter_no_next_filter)
{
  gint frame = model->get_start_frame_of_next_filter(201);
  BOOST_CHECK_EQUAL(frame, -1);
}


BOOST_AUTO_TEST_CASE(test_get_start_frame_of_next_filter_empty_model)
{
  fg::FilterList empty_list;
  Glib::RefPtr<mdl::FilterListModel2> empty_model = mdl::FilterListModel2::create(empty_list);
  gint frame = empty_model->get_start_frame_of_next_filter(50);
  BOOST_CHECK_EQUAL(frame, -1);
}


BOOST_AUTO_TEST_CASE(test_insert)
{
  model->insert(151, fg::filter_ptr(new fg::DelogoFilter(10, 20, 30, 40)));

  BOOST_CHECK_EQUAL(list.size(), 4);
  BOOST_CHECK_EQUAL(list.get_by_position(2)->first, 151);

  BOOST_CHECK_EQUAL(items_changed_calls, 1);
  BOOST_CHECK_EQUAL(received_position[0], 2);
  BOOST_CHECK_EQUAL(received_removed[0], 0);
  BOOST_CHECK_EQUAL(received_added[0], 1);
}


BOOST_AUTO_TEST_CASE(test_insert_for_row_that_already_exists)
{
  BOOST_CHECK_THROW(model->insert(101, fg::filter_ptr(new fg::DelogoFilter(10, 20, 30, 40))),
                    mdl::DuplicateRowException);

  BOOST_CHECK_EQUAL(list.get_by_start_frame(101)->second->type(), fg::FilterType::NO_OP);
}


BOOST_AUTO_TEST_CASE(test_remove_filter)
{
  model->remove(101);

  BOOST_CHECK_EQUAL(list.size(), 2);
  BOOST_CHECK_EQUAL(list.get_by_position(0)->first, 1);
  BOOST_CHECK_EQUAL(list.get_by_position(1)->first, 201);

  BOOST_CHECK_EQUAL(items_changed_calls, 1);
  BOOST_CHECK_EQUAL(received_position[0], 1);
  BOOST_CHECK_EQUAL(received_removed[0], 1);
  BOOST_CHECK_EQUAL(received_added[0], 0);
}


BOOST_AUTO_TEST_CASE(test_remove_nonexisting_filter)
{
  model->remove(111);

  BOOST_CHECK_EQUAL(list.size(), 3);

  BOOST_CHECK_EQUAL(items_changed_calls, 0);
}


BOOST_AUTO_TEST_CASE(should_allow_changing_the_filter)
{
  auto new_filter = fg::filter_ptr(new fg::DrawboxFilter(10, 10, 10, 10));
  model->change_filter(101, new_filter);

  BOOST_CHECK_EQUAL(list.size(), 3);
  BOOST_CHECK_EQUAL(list.get_by_start_frame(101)->second->type(), fg::FilterType::DRAWBOX);

  BOOST_CHECK_EQUAL(items_changed_calls, 1);
  BOOST_CHECK_EQUAL(received_position[0], 1);
  BOOST_CHECK_EQUAL(received_removed[0], 1);
  BOOST_CHECK_EQUAL(received_added[0], 1);
}


BOOST_AUTO_TEST_CASE(should_ignore_attempt_to_change_nonexisting_filter)
{
  auto new_filter = fg::filter_ptr(new fg::DrawboxFilter(10, 10, 10, 10));
  model->change_filter(102, new_filter);

  BOOST_CHECK_EQUAL(list.size(), 3);
  BOOST_CHECK_EQUAL(list.get_by_start_frame(101)->second->type(), fg::FilterType::NO_OP);

  BOOST_CHECK_EQUAL(items_changed_calls, 0);
}


BOOST_AUTO_TEST_CASE(should_change_start_frame)
{
  model->change_start_frame(101, 301);

  BOOST_TEST(list.size() == 3);
  BOOST_TEST(list.get_by_start_frame(301)->second->type() == fg::FilterType::NO_OP);

  BOOST_CHECK_EQUAL(items_changed_calls, 2);

  BOOST_CHECK_EQUAL(received_position[0], 1);
  BOOST_CHECK_EQUAL(received_removed[0], 1);
  BOOST_CHECK_EQUAL(received_added[0], 0);

  BOOST_CHECK_EQUAL(received_position[1], 2);
  BOOST_CHECK_EQUAL(received_removed[1], 0);
  BOOST_CHECK_EQUAL(received_added[1], 1);
}


BOOST_AUTO_TEST_CASE(should_change_start_frame_overwriting_existing_filter)
{
  model->change_start_frame(101, 201);

  BOOST_TEST(list.size() == 2);
  BOOST_TEST(list.get_by_start_frame(201)->second->type() == fg::FilterType::NO_OP);

  BOOST_CHECK_EQUAL(items_changed_calls, 2);

  BOOST_CHECK_EQUAL(received_position[0], 1);
  BOOST_CHECK_EQUAL(received_removed[0], 1);
  BOOST_CHECK_EQUAL(received_added[0], 0);

  BOOST_CHECK_EQUAL(received_position[1], 1);
  BOOST_CHECK_EQUAL(received_removed[1], 1);
  BOOST_CHECK_EQUAL(received_added[1], 1);
}


BOOST_AUTO_TEST_CASE(should_ignore_attempt_to_change_start_frame_of_nonexisting_filter)
{
  model->change_start_frame(100, 301);

  BOOST_TEST(list.size() == 3);
  BOOST_TEST(list.get_by_start_frame(1)->second->type() == fg::FilterType::DELOGO);
  BOOST_TEST(list.get_by_start_frame(101)->second->type() == fg::FilterType::NO_OP);
  BOOST_TEST(list.get_by_start_frame(201)->second->type() == fg::FilterType::DRAWBOX);

  BOOST_CHECK_EQUAL(items_changed_calls, 0);
}


/*
void test_start_frame_and_x(const Glib::RefPtr<mdl::FilterListModel>& model, int start_frame, int x)
{
  BOOST_TEST_CONTEXT("x = " << x) {
    auto iter = model->get_by_start_frame(start_frame);
    BOOST_REQUIRE(iter);
    fg::filter_ptr filter = (*iter)[model->columns.filter];
    std::shared_ptr<fg::DelogoFilter> delogo = std::dynamic_pointer_cast<fg::DelogoFilter>(filter);
    BOOST_CHECK_EQUAL(delogo->x(), x);
  }
}

BOOST_AUTO_TEST_CASE(should_shift_start_frames_backwards)
{
  fg::FilterList list;
  for (int i = 0; i <= 9; ++i) {
    list.insert(100*i + 1, fg::filter_ptr(new fg::DelogoFilter(i, i, i, i)));
  }
  Glib::RefPtr<mdl::FilterListModel> model = mdl::FilterListModel::create(list);

  std::pair<int, int> frames = model->shift_frames(300, 611, -1);

  BOOST_CHECK_EQUAL(frames.first, 301);
  BOOST_CHECK_EQUAL(frames.second, 601);

  BOOST_CHECK_EQUAL(model->children().size(), 10);
  for (int i = 0; i <= 2; ++i) {
    test_start_frame_and_x(model, 100*i + 1, i);
  }
  for (int i = 3; i <= 6; ++i) {
    test_start_frame_and_x(model, 100*i, i);
  }
  for (int i = 7; i <= 9; ++i) {
    test_start_frame_and_x(model, 100*i + 1, i);
  }
}

BOOST_AUTO_TEST_CASE(should_shift_start_frames_forwards)
{
  fg::FilterList list;
  for (int i = 0; i <= 9; ++i) {
    list.insert(100*i + 1, fg::filter_ptr(new fg::DelogoFilter(i, i, i, i)));
  }
  Glib::RefPtr<mdl::FilterListModel> model = mdl::FilterListModel::create(list);

  std::pair<int, int> frames = model->shift_frames(700, 1100, 1);

  BOOST_CHECK_EQUAL(frames.first, 701);
  BOOST_CHECK_EQUAL(frames.second, 901);

  BOOST_CHECK_EQUAL(model->children().size(), 10);
  for (int i = 0; i <= 6; ++i) {
    test_start_frame_and_x(model, 100*i + 1, i);
  }
  for (int i = 7; i <= 9; ++i) {
    test_start_frame_and_x(model, 100*i + 2, i);
  }
}
*/
BOOST_AUTO_TEST_SUITE_END()
