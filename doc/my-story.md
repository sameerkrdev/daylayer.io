# Why I am building Daylayer

I used Linux for the first time in 2025, just because of peer pressure, and because I wanted to do OSS, which was not possible on Windows or WSL. So I switched to Linux, to Ubuntu. Switching from Windows to Linux was very difficult for me, because I had fully customised Windows as per my needs and work, and getting the same behaviour of Windows and Mac is rare in Linux. So I started searching for apps and extensions to improve the experience. After a lot of hard work and spending weeks, I was able to mimic somewhere around 70-75% of the behaviour, after installing a bazillion extensions and apps, and with those came headaches too.

After that, the next 2 weeks were chill. Then one day, suddenly, my laptop fully crashed and the GUI got stuck. Then someone told me that Linux is not compatible with the GPU. At that time I was screwed, literally weeks of work. I tried multiple things but found no solution.

So I decided to switch to a distro which supports the GPU. Then again hours of research, then I chose Pop!_OS, then again set up the whole workspace. After that it worked for a few months, and then again I started facing issues, like GPU and driver issues. Then I reinstalled Pop!_OS, and after opening the laptop with the new Pop!_OS, I realised that they had just changed the whole UI, which was now again conflicting with my workspace setup. Also, I didn't like the UI.

So I decided to switch back to Windows again and started working via WSL. But again, because of GSoC, I started doing OSS, and this time I used WSL. But in this too I faced some issues: because of WSL my whole laptop was getting stuck and lagging, because WSL alone takes 10 GB of RAM. Also, I am working on one Kubernetes-related repo, and Windows is not recommended for it.

So last week I again switched to Linux, but this time normal Ubuntu. And this time the situation is different, because this time I have Claude Code, and I was so confident that Claude Code would fix all my GPU and configuration related issues very easily, and it did. But again I faced the same workspace setup issue: matching the behaviour of Mac and Windows. So again I was searching for tools, and currently I have installed almost 15 extensions and 5 apps to mimic the experience that Mac and Windows provide. But still, those separate apps and extensions work on their own, and sometimes they conflict with each other, which is very frustrating too.

And yesterday I felt like: wait, I have Claude Code, why not make the tool that I need for myself? So I started working on this, and after a few days I was able to clone all those tools. And again I thought: why not launch this to the public as open source, since Linux means open source, and for my Linux family?

So I have decided to make a platform which will have all the tools and features that a normal user and a developer need in their day-to-day life, in one application itself. No more juggling and installing multiple extensions, and no more separate apps, conflicts and wasted time.

My aim is to make a platform which will be:

- completely open source
- completely free
- keeping your data on your device, which means no more data leaks and privacy concerns
- full of required tools
- full of AI-related things
- fully optimised to run on any device, even low to low-end devices
- only one app required to install to work

Currently I have added the command palette (similar to what Mac has), screenshot and screen video related tools, and an image editor. And I know it is going to take a long time to build and market it to normal users. So that's why I am inviting everyone to contribute to Daylayer, to make Daylayer the ultimate platform.
