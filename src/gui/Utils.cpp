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
#include <string>
#include <iomanip>
#include <utility>

#include <gtkmm.h>

#include "Utils.hpp"


namespace mdl {
  static bool confirmation_dialog(Gtk::Window* parent,
                                  const Glib::ustring& msg,
                                  const Glib::ustring& txt_destructive,
                                  const Glib::ustring& txt_safe);
  static void confirmation_dialog_callback(const Glib::RefPtr<Gio::AsyncResult>& asyncresult,
                                           const Glib::RefPtr<Gtk::AlertDialog>& dialog,
                                           bool& result,
                                           bool& dialog_finished);
  static void wait_dialog(bool& dialog_finished);
}


bool mdl::file_exists(const std::string& file)
{
  return Glib::file_test(file, Glib::FileTest::EXISTS);
}


int mdl::run_dialog_sync(Gtk::Dialog& dlg)
{
  bool was_modal = dlg.get_modal();
  if (!was_modal) {
    dlg.set_modal(true);
  }

  if (!dlg.get_visible()) {
    dlg.set_visible();
  }

  int response_id = Gtk::ResponseType::NONE;
  bool responded = false;
  sigc::connection sig_response = dlg.signal_response().connect(
    [&response_id, &responded](int id) {
      response_id = id;
      responded = true;
    });

  Glib::RefPtr<Glib::MainContext> context = Glib::MainContext::get_default();
  while (!responded) {
    context->iteration(true);
  }

  sig_response.disconnect();

  if (!was_modal) {
    dlg.set_modal(false);
  }
  dlg.close();

  return response_id;
}


void mdl::message_dialog(Gtk::Window& parent, const Glib::ustring& msg)
{
  auto dlg = Gtk::AlertDialog::create(msg);
  dlg->show(parent);
}


bool mdl::confirmation_dialog(const Glib::ustring& msg,
                              const Glib::ustring& txt_destructive,
                              const Glib::ustring& txt_safe)
{
  return confirmation_dialog(nullptr, msg, txt_destructive, txt_safe);
}


bool mdl::confirmation_dialog(Gtk::Window& parent,
                              const Glib::ustring& msg,
                              const Glib::ustring& txt_destructive,
                              const Glib::ustring& txt_safe)
{
  return confirmation_dialog(&parent, msg, txt_destructive, txt_safe);
}


bool mdl::confirmation_dialog(Gtk::Window* parent,
                              const Glib::ustring& msg,
                              const Glib::ustring& txt_destructive,
                              const Glib::ustring& txt_safe)
{
  auto dialog = Gtk::AlertDialog::create(msg);
  dialog->set_buttons({txt_destructive, txt_safe});
  dialog->set_cancel_button(1);
  dialog->set_default_button(1);

  bool result;
  bool dialog_finished = false;
  auto callback = [&](const Glib::RefPtr<Gio::AsyncResult>& asyncresult) {
    confirmation_dialog_callback(asyncresult, dialog, result, dialog_finished);
  };
  if (parent) {
    dialog->choose(*parent, callback);
  } else {
    dialog->choose(callback);
  }
  wait_dialog(dialog_finished);
  return result;
}


void mdl::confirmation_dialog_callback(const Glib::RefPtr<Gio::AsyncResult>& asyncresult,
                                       const Glib::RefPtr<Gtk::AlertDialog>& dialog,
                                       bool& result,
                                       bool& dialog_finished)
{
  gint button = dialog->choose_finish(asyncresult);
  result = button == 0;
  dialog_finished = true;
}


void mdl::wait_dialog(bool& dialog_finished)
{
  while (!dialog_finished) {
    Glib::MainContext::get_default()->iteration(true);
  }
}


std::string mdl::format_time(long ms)
{
  int seconds = ms / 1000;
  ms %= 1000;
  int minutes = seconds / 60;
  seconds %= 60;

  std::ostringstream oss;
  oss << std::setfill('0') << std::setw(2) << minutes
      << ":"
      << std::setfill('0') << std::setw(2) << seconds
      << "."
      << std::setfill('0') << std::setw(3) << ms;

  return oss.str();
}


std::string mdl::format_time_with_hour(long ms)
{
  int seconds = ms / 1000;
  ms %= 1000;
  int minutes = seconds / 60;
  seconds %= 60;
  int hours = minutes / 60;
  minutes %= 60;

  std::ostringstream oss;
  oss << hours
      << ":"
      << std::setfill('0') << std::setw(2) << minutes
      << ":"
      << std::setfill('0') << std::setw(2) << seconds
      << "."
      << std::setfill('0') << std::setw(3) << ms;

  return oss.str();
}


std::string mdl::format_time_based_on_total(long ms, long total_ms)
{
  const long one_hour = 60*60*1000;

  if (total_ms >= one_hour) {
    return format_time_with_hour(ms);
  } else {
    return format_time(ms);
  }
}

