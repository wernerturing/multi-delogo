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
#include <cerrno>
#include <string>
#include <iostream>
#include <fstream>
#include <optional>

#include <gtkmm.h>
#include <glibmm/i18n.h>

#include "filter-generator/FilterData.hpp"
#include "filter-generator/Exceptions.hpp"

#include "common/Exceptions.hpp"
#include "common/FrameProvider.hpp"

#include "MultiDelogoApp.hpp"
#include "InitialWindow.hpp"
#include "MovieWindow.hpp"
#include "Utils.hpp"

using namespace mdl;


const std::string MultiDelogoApp::ACTION_NEW = "app.new";
const std::string MultiDelogoApp::ACTION_OPEN = "app.open";
const std::string MultiDelogoApp::EXTENSION_ = "mdl";


MultiDelogoApp::MultiDelogoApp()
  : Gtk::Application("wt.multi-delogo", Gio::Application::Flags::HANDLES_OPEN)
  , initial_window_(nullptr)
{
  add_action("new", sigc::mem_fun(*this, &MultiDelogoApp::on_new_project));
  add_action("open", sigc::mem_fun(*this, &MultiDelogoApp::on_open_project));

  add_main_option_entry(OptionType::BOOL, "version", '\0', _("Outputs application version and exits"));
  add_main_option_entry(OptionType::BOOL, "verbose", 'v', _("Outputs debugging information"));
  signal_handle_local_options().connect(sigc::mem_fun(*this, &MultiDelogoApp::handle_options), true);
}


Glib::RefPtr<MultiDelogoApp> MultiDelogoApp::create()
{
  return Glib::make_refptr_for_instance<MultiDelogoApp>(new MultiDelogoApp());
}


int MultiDelogoApp::handle_options(const Glib::RefPtr<Glib::VariantDict>& options)
{
  bool version = false;
  options->lookup_value("version", version);
  if (version) {
    std::cout << "multi-delogo version " << PACKAGE_VERSION << std::endl;
    std::cout << "Copyright (C) 2018-2026 Werner Turing <werner.turing@protonmail.com>" << std::endl;
    return 0;
  }

  options->lookup_value("verbose", verbose_);

  return -1;
}


void MultiDelogoApp::on_activate()
{
  initial_window_ = InitialWindow::create();
  register_window(initial_window_);
}


void MultiDelogoApp::on_open(const Gio::Application::type_vec_files& files,
                             const Glib::ustring& hint)
{
  for (Glib::RefPtr<Gio::File> file: files) {
    open_file(file);
  }
}


void MultiDelogoApp::open_file(const Glib::RefPtr<Gio::File>& gfile)
{
  open_file(gfile->get_path());
}


void MultiDelogoApp::open_file(const std::string& file)
{
  maybe_Project mpr = open_or_create_project(file);
  if (!mpr) {
    return;
  }

  Glib::RefPtr<FrameProvider> frame_provider = open_movie(*(mpr->filter_data));
  if (!frame_provider) {
    return;
  }

  MovieWindow* window = MovieWindow::create(mpr->file,
                                            std::move(mpr->filter_data),
                                            frame_provider,
                                            *this);
  register_window(window);
}


MultiDelogoApp::maybe_Project MultiDelogoApp::open_or_create_project(const std::string& file)
{
  std::ifstream file_stream(file);
  if (!file_stream.is_open()) {
    auto msg = Glib::ustring::compose(_("Could not open file %1: %2"),
                                      file, Glib::strerror(errno));
    error_dialog(msg);
    return std::nullopt;
  }

  if (fg::FilterData::is_filter_data(file_stream)) {
    file_stream.seekg(0);
    return open_project(file, file_stream);
  } else {
    return create_project(file);
  }
}


MultiDelogoApp::maybe_Project MultiDelogoApp::open_project(const std::string& project_file, std::istream& project_file_stream)
{
  std::unique_ptr<fg::FilterData> filter_data(new fg::FilterData());
  try {
    filter_data->load(project_file_stream);
  } catch (fg::Exception& e) {
    auto msg = Glib::ustring::compose(_("Invalid data in file %1"), project_file);
    error_dialog(msg);
    return std::nullopt;
  }

  Project pr{.file = project_file, .filter_data = std::move(filter_data)};
  return pr;
}


MultiDelogoApp::maybe_Project MultiDelogoApp::create_project(const std::string& movie_file)
{
  std::string project_file = movie_file + "." + EXTENSION_;
  if (file_exists(project_file)
      && !confirmation_dialog(Glib::ustring::compose(_("There is already a project corresponding to movie %1. If you start a new project all your previous work will be lost."), movie_file),
                              _("Start a _new project"),
                              _("_Continue existing project"))) {
    open_file(project_file);
    return std::nullopt;
  }

  std::unique_ptr<fg::FilterData> filter_data(new fg::FilterData());
  filter_data->set_movie_file(movie_file);

  Project pr{.file = project_file,
             .filter_data = std::move(filter_data)};
  return pr;
}


Glib::RefPtr<FrameProvider> MultiDelogoApp::open_movie(fg::FilterData& filter_data)
{
  if (!select_new_movie_file_if_necessary(filter_data)) {
    return Glib::RefPtr<FrameProvider>();
  }

  try {
    return create_frame_provider(filter_data.movie_file());
  } catch (VideoNotOpenedException& e) {
    auto msg = Glib::ustring::compose(_("File %1 not recognized as video or multi-delogo data"), filter_data.movie_file());
    error_dialog(msg);
    return Glib::RefPtr<FrameProvider>();
  }
}


bool MultiDelogoApp::select_new_movie_file_if_necessary(fg::FilterData& filter_data)
{
  std::ifstream stream(filter_data.movie_file());
  if (stream.is_open()) {
    stream.close();
    return true;
  }

  bool dialog_finished = false;

  auto msg = Glib::ustring::compose(_("Movie file %1 in project could not be opened. Please select the movie file."), filter_data.movie_file());
  auto alert = Gtk::AlertDialog::create(msg);
  auto wait_dialog = [&](const Glib::RefPtr<Gio::AsyncResult>& result) {
    alert->choose_finish(result);
    dialog_finished = true;
  };
  if (initial_window_) {
    alert->choose(*initial_window_, wait_dialog);
  } else {
    alert->choose(wait_dialog);
  }
  while (!dialog_finished) {
    Glib::MainContext::get_default()->iteration(true);
  }

  dialog_finished = false;
  bool file_selected = false;
  select_movie_file([&](const Glib::RefPtr<Gio::AsyncResult>& result,
                        const Glib::RefPtr<Gtk::FileDialog>& dialog) {
    try {
      auto file = dialog->open_finish(result);
      filter_data.set_movie_file(file->get_path());
      file_selected = true;
    } catch (const Gtk::DialogError& err) {
      file_selected = false;
    }
    dialog_finished = true;
  });
  while (!dialog_finished) {
    Glib::MainContext::get_default()->iteration(true);
  }

  return file_selected;
}


void MultiDelogoApp::register_window(Gtk::ApplicationWindow* window)
{
  if (window != initial_window_ && initial_window_) {
    initial_window_->close();
    delete initial_window_;
    initial_window_ = nullptr;
  }

  add_window(*window);
  window->present();
}


void MultiDelogoApp::save_project(const std::string& project_file,
                                  const fg::FilterData& filter_data)
{
  std::ofstream file_stream(project_file);
  if (!file_stream.is_open()) {
    auto msg = Glib::ustring::compose(_("Could not open file %1: %2"),
                                      project_file, Glib::strerror(errno));
    error_dialog(msg);
    return;
  }

  filter_data.save(file_stream);
}


void MultiDelogoApp::on_new_project()
{
  select_movie_file(sigc::mem_fun(*this, &MultiDelogoApp::open_file_callback));
}


void MultiDelogoApp::on_open_project()
{
  select_project_file(sigc::mem_fun(*this, &MultiDelogoApp::open_file_callback));
}


void MultiDelogoApp::select_movie_file(FileOpenCallback callback)
{
  auto filter_movies = Gtk::FileFilter::create();
  filter_movies->set_name(_("Movies"));
#if !defined(__MINGW32__) && !defined(__APPLE__)
  filter_movies->add_mime_type("video/*");
#else // No wildcard mime support in Windows/Mac
  filter_movies->add_pattern("*.avi");
  filter_movies->add_pattern("*.flv");
  filter_movies->add_pattern("*.mkv");
  filter_movies->add_pattern("*.mp4");
  filter_movies->add_pattern("*.webm");
  filter_movies->add_pattern("*.wmv");
#endif

  select_file_for_open(_("Select video file"), filter_movies, callback);
}


void MultiDelogoApp::select_project_file(FileOpenCallback callback)
{
  auto filter_mdl = Gtk::FileFilter::create();
  filter_mdl->set_name(_("Project files"));
  filter_mdl->add_pattern(Glib::ustring::compose("*.%1", EXTENSION_));

  return select_file_for_open(_("Open project"), filter_mdl, callback);
}


void MultiDelogoApp::select_file_for_open(const std::string& title,
                                          const Glib::RefPtr<Gtk::FileFilter>& filter,
                                          FileOpenCallback callback)
{
  auto dlg = Gtk::FileDialog::create();
  dlg->set_title(title);

  auto filter_all = Gtk::FileFilter::create();
  filter_all->set_name(_("All files"));
  filter_all->add_pattern("*");

  auto filters = Gio::ListStore<Gtk::FileFilter>::create();
  filters->append(filter);
  filters->append(filter_all);
  dlg->set_filters(filters);

  auto bound_callback = sigc::bind(callback, dlg);

  if (initial_window_) {
    dlg->open(*initial_window_, bound_callback);
  } else {
    dlg->open(bound_callback);
  }
}


void MultiDelogoApp::open_file_callback(const Glib::RefPtr<Gio::AsyncResult>& result,
                                        const Glib::RefPtr<Gtk::FileDialog>& dialog)
{
  try {
    auto file = dialog->open_finish(result);
    open_file(file);
  } catch (const Gtk::DialogError& err) {
    // No file selected
  }
}


void MultiDelogoApp::error_dialog(const Glib::ustring& message)
{
  if (initial_window_) {
    message_dialog(*initial_window_, message);
  } else {
    // Special case when there is no window (errors from the
    // command line, for example). It is necessary to wait for
    // the dialog.
    bool dialog_finished = false;
    auto dlg = Gtk::AlertDialog::create(message);
    dlg->choose([&](const Glib::RefPtr<Gio::AsyncResult>& result) {
      dlg->choose_finish(result);
      dialog_finished = true;
    });
    while (!dialog_finished) {
      Glib::MainContext::get_default()->iteration(true);
    }
  }
}


bool MultiDelogoApp::is_verbose() const
{
  return verbose_;
}
