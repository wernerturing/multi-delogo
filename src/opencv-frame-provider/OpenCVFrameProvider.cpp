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

#include <glibmm/object.h>
#include <glibmm/refptr.h>
#include <cairomm/surface.h>

#include <opencv2/videoio.hpp>
#include <opencv2/imgproc.hpp>

#include "gui/common/Exceptions.hpp"

#include "OpenCVFrameProvider.hpp"

using namespace mdl::opencv;


OpenCVFrameProvider::OpenCVFrameProvider(std::unique_ptr<cv::VideoCapture> video)
  : FrameProvider()
  , video_(std::move(video))
  , current_frame_(-1)
{
}


void OpenCVFrameProvider::get_frame(int frame_number, const Glib::RefPtr<Cairo::ImageSurface>& surface)
{
  if (frame_number != current_frame_ + 1) {
    video_->set(cv::CAP_PROP_POS_FRAMES, frame_number);
  }
  current_frame_ = frame_number;

  bool success = video_->read(frame_);
  if (!success) {
    throw mdl::FrameNotAvailableException(current_frame_);
  }

  surface->flush();
  cv::Mat cairo_buffer_wrapper(frame_.rows, frame_.cols,
                               CV_8UC4,
                               surface->get_data(),
                               surface->get_stride());
  cv::cvtColor(frame_, cairo_buffer_wrapper, cv::COLOR_BGR2BGRA);
  surface->mark_dirty();
}


int OpenCVFrameProvider::get_frame_width()
{
  return video_->get(cv::CAP_PROP_FRAME_WIDTH);
}


int OpenCVFrameProvider::get_frame_height()
{
  return video_->get(cv::CAP_PROP_FRAME_HEIGHT);
}


int OpenCVFrameProvider::get_number_of_frames()
{
  return video_->get(cv::CAP_PROP_FRAME_COUNT);
}


double OpenCVFrameProvider::get_fps()
{
  return video_->get(cv::CAP_PROP_FPS);
}


long OpenCVFrameProvider::get_duration()
{
  return get_number_of_frames() / get_fps() * 1000;
}
